// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SweepSession.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace rf
{

namespace
{

// The control thread re-checks the device this often even when nothing was asked of it: hot-plug and unplug
// detection.
constexpr auto kPollInterval = std::chrono::seconds(1);

// Default bin widths: fine enough on 2.4 GHz to show a 1 MHz Bluetooth hop, and on the wide 5/6 GHz bands several
// bins per 20 MHz channel without a huge bin count.
constexpr double kDefaultBinWidthHz24 = 500'000.0;
constexpr double kDefaultBinWidthHzWide = 2'000'000.0;

constexpr int kDefaultHistorySweeps = 500;

// The stream stats are polled about once per kPollInterval; a shorter window keeps a poll that comes a little early
// from skipping an update
constexpr auto kStreamRateWindow = std::chrono::milliseconds(500);

} // namespace

SweepSession::SweepSession(ISpectrumScanner& scanner, std::function<void()> onChange)
	: _scanner(scanner), _onChange(std::move(onChange)), _persistence(kDefaultHistorySweeps),
	  _streamCpuRate(kStreamRateWindow), _blockRate(kStreamRateWindow)
{
	for (wifi::Band band : wifi::kSupportedBands)
		_desired.bands[wifi::SupportedBandIndex(band)] = DefaultBandSettings(band);
}

SweepSession::~SweepSession() { Stop(); }

wifi::FrequencyRange SweepSession::SweepRangeOf(wifi::Band band) const
{
	wifi::FrequencyRange span = wifi::ChannelPlan(band).FrequencySpan();
	uint32_t stepMhz = Limits().stepMhz;
	// Same rounding as hackrf_sweep: whole steps from the low edge, at least one
	uint32_t steps = 1 + (span.highMhz - span.lowMhz - 1) / stepMhz;
	return wifi::FrequencyRange{span.lowMhz, span.lowMhz + steps * stepMhz};
}

int SweepSession::StepCountOf(wifi::Band band) const
{
	wifi::FrequencyRange range = SweepRangeOf(band);
	return static_cast<int>((range.highMhz - range.lowMhz) / Limits().stepMhz);
}

int SweepSession::BinCountOf(wifi::Band band, int fftSize) const
{
	// Every step is one sample rate wide, i.e. fftSize bins
	return StepCountOf(band) * fftSize;
}

BandSettings SweepSession::DefaultBandSettings(wifi::Band band) const
{
	const DeviceLimits& limits = Limits();
	double targetBinWidthHz = band == wifi::Band::GHz2_4 ? kDefaultBinWidthHz24 : kDefaultBinWidthHzWide;

	// The FFT length whose bin width is closest to the target on a log scale
	auto distance = [&](int fftSize)
	{
		return std::abs(std::log(static_cast<double>(limits.sampleRateHz) / fftSize / targetBinWidthHz));
	};
	int bestFftSize = limits.fftSizes.front();
	for (int fftSize : limits.fftSizes)
		if (distance(fftSize) < distance(bestFftSize))
			bestFftSize = fftSize;

	BandSettings settings;
	settings.resolution = SweepResolution{limits.blocksPerStepStops.front(), bestFftSize};
	settings.historySweeps = kDefaultHistorySweeps;
	return settings;
}

void SweepSession::Start()
{
	if (_controlThread.joinable())
		return;
	_controlThread = std::jthread(
		[this](std::stop_token stopToken)
		{
			ControlLoop(stopToken);
		});
}

void SweepSession::Stop()
{
	if (!_controlThread.joinable())
		return;
	_controlThread.request_stop();
	_controlThread.join();
}

void SweepSession::SetActive(bool active)
{
	{
		std::lock_guard lock(_mutex);
		_desired.active = active;
		++_desired.revision;
	}
	_wake.notify_all();
}

void SweepSession::SetRunning(bool running)
{
	{
		std::lock_guard lock(_mutex);
		_desired.running = running;
		++_desired.revision;
	}
	_wake.notify_all();
}

void SweepSession::SetBand(wifi::Band band)
{
	{
		std::lock_guard lock(_mutex);
		_desired.band = band;
		++_desired.revision;
	}
	_wake.notify_all();
}

void SweepSession::SetBandSettings(wifi::Band band, const BandSettings& settings)
{
	{
		std::lock_guard lock(_mutex);
		_desired.bands[wifi::SupportedBandIndex(band)] = settings;
		++_desired.revision;
	}
	_wake.notify_all();
}

bool SweepSession::IsRunning() const
{
	std::lock_guard lock(_mutex);
	return _desired.running;
}

BandSettings SweepSession::GetBandSettings(wifi::Band band) const
{
	std::lock_guard lock(_mutex);
	return _desired.bands[wifi::SupportedBandIndex(band)];
}

SessionStatus SweepSession::GetStatus() const
{
	std::lock_guard lock(_mutex);
	return _status;
}

void SweepSession::OnSweepStarted(const SweepGrid& grid) { _persistence.OnSweepStarted(grid); }

void SweepSession::OnTuning(const TuningCapture& capture) { _persistence.OnTuning(capture); }

void SweepSession::OnSweepFinished()
{
	_persistence.OnSweepFinished();
	_onChange();
}

void SweepSession::ControlLoop(std::stop_token stopToken)
{
	while (!stopToken.stop_requested())
	{
		DesiredState desired;
		{
			std::lock_guard lock(_mutex);
			desired = _desired;
		}

		Reconcile(desired);

		std::unique_lock lock(_mutex);
		_wake.wait_for(lock, stopToken, kPollInterval,
			[&]
			{
				return _desired.revision != desired.revision;
			});
	}
	StopAndClose();
}

void SweepSession::Reconcile(const DesiredState& desired)
{
	if (!desired.active)
	{
		StopAndClose();
		Publish(_scanner.IsDevicePresent() ? DeviceState::Ready : DeviceState::NoDevice);
		return;
	}

	if (!_scanner.IsOpen())
	{
		if (!_scanner.IsDevicePresent())
		{
			Publish(DeviceState::NoDevice);
			return;
		}
		if (!_scanner.Open())
		{
			Publish(DeviceState::Error, _scanner.GetLastError());
			return;
		}
	}

	if (!desired.running)
	{
		// The persistence stays as it is: a stopped sweep freezes the view.
		if (_applied.sweeping)
			_scanner.StopSweep();
		_applied.sweeping = false;
		Publish(DeviceState::Stopped);
		return;
	}

	// A sweep that stopped delivering data on its own: the device was unplugged or failed. Close it; the next pass
	// reopens it if it is still there.
	if (_applied.sweeping && !_scanner.IsStreaming())
	{
		StopAndClose();
		Publish(DeviceState::Error, "The HackRF stopped streaming");
		return;
	}

	const BandSettings& settings = desired.bands[wifi::SupportedBandIndex(desired.band)];
	SweepSettings sweep{SweepRangeOf(desired.band), settings.resolution};

	if (!_applied.sweeping || sweep != _applied.sweep)
	{
		// Any change to the settings, band, mode or run toggle tries again; the error stays published until then.
		if (_failedStartRevision == desired.revision)
			return;

		// A new range or resolution starts a fresh persistence. Resuming the same sweep after the run toggle or a
		// mode switch keeps it.
		if (sweep != _applied.sweep)
			_persistence.Reset();
		_persistence.SetHistory(settings.historySweeps);
		if (!_scanner.StartSweep(sweep, settings.receiver, *this))
		{
			// The device stays open, so the error is shown with its board and firmware
			_failedStartRevision = desired.revision;
			Publish(DeviceState::Error, _scanner.GetLastError());
			return;
		}
		_failedStartRevision.reset();
		_applied = AppliedState{true, sweep, settings.receiver, settings.historySweeps};
		_streamStats = StreamStats{};
		_streamCpuRate.Reset();
		_blockRate.Reset();
	}
	else
	{
		// Gains, amp, filter and antenna power apply while the sweep runs
		if (settings.receiver != _applied.receiver)
		{
			if (!_scanner.ApplyReceiverSettings(settings.receiver))
			{
				std::string error = _scanner.GetLastError();
				StopAndClose();
				Publish(DeviceState::Error, error);
				return;
			}
			_applied.receiver = settings.receiver;
		}
		if (settings.historySweeps != _applied.historySweeps)
		{
			_persistence.SetHistory(settings.historySweeps);
			_applied.historySweeps = settings.historySweeps;
		}
	}
	UpdateStreamStats();
	Publish(DeviceState::Sweeping);
}

void SweepSession::UpdateStreamStats()
{
	StreamCounters counters = _scanner.GetStreamCounters();
	auto now = std::chrono::steady_clock::now();
	_streamCpuRate.Update(counters.streamThreadCpuNs, now);
	_blockRate.Update(counters.blocksReceived, now);

	if (counters.blocksDropped > _streamStats.blocksDropped)
		_streamStats.lastDropTime = now;
	if (std::optional<double> cpuNsPerSecond = _streamCpuRate.PerSecond())
		_streamStats.streamThreadLoadPercent = utils::CpuLoadPercent(*cpuNsPerSecond);
	_streamStats.blocksPerSecond = _blockRate.PerSecond();
	_streamStats.blocksReceived = counters.blocksReceived;
	_streamStats.blocksDropped = counters.blocksDropped;
	_streamStats.deviceShortfalls = counters.deviceShortfalls;
}

void SweepSession::StopAndClose()
{
	_scanner.Close();
	_applied.sweeping = false;
}

void SweepSession::Publish(DeviceState state, std::string lastError)
{
	std::optional<DeviceInfo> device = _scanner.GetDeviceInfo();
	bool changed = false;
	{
		std::lock_guard lock(_mutex);
		bool deviceChanged = device.has_value() != _status.device.has_value() ||
			(device && device->serialSuffix != _status.device->serialSuffix);
		// The stream stats alone don't count as a change: while sweeping, every finished sweep redraws anyway
		changed = state != _status.state || lastError != _status.lastError || deviceChanged;
		std::optional<StreamStats> stream;
		if (state == DeviceState::Sweeping)
			stream = _streamStats;
		_status = SessionStatus{state, std::move(device), std::move(lastError), std::move(stream)};
	}
	if (changed)
		_onChange();
}

} // namespace rf
