// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "ISpectrumScanner.hpp"
#include "PersistenceHistogram.hpp"
#include "utils/RateMeter.hpp"
#include <array>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>

namespace rf
{

enum class DeviceState
{
	// No device attached
	NoDevice,
	// Attached but not in use: the Spectrum+RF mode isn't shown
	Ready,
	Sweeping,
	// Open, with the run toggle off
	Stopped,
	// Opening or sweeping failed; SessionStatus::lastError says why. Retried every second.
	Error,
};

// How the running sweep's data stream keeps up, since it started. The rates are nullopt until measured.
struct StreamStats
{
	// Load of the thread that decodes the stream, in % of one core. Near 100 it can't keep up and data is lost.
	std::optional<double> streamThreadLoadPercent;
	std::optional<double> blocksPerSecond;
	uint64_t blocksReceived{0};
	uint64_t blocksDropped{0};
	// nullopt when the firmware can't report them
	std::optional<uint32_t> deviceShortfalls;
	// When blocksDropped last grew
	std::optional<std::chrono::steady_clock::time_point> lastDropTime;
};

struct SessionStatus
{
	DeviceState state{DeviceState::NoDevice};
	// Known while the device is open
	std::optional<DeviceInfo> device;
	std::string lastError;
	// Set while sweeping
	std::optional<StreamStats> stream;
};

// Drives an ISpectrumScanner for the Spectrum+RF mode. The render thread only states what it wants (mode shown,
// run toggle, band, settings); a control thread opens, configures, starts and stops the device to match, so no
// USB I/O ever blocks a frame. While the mode is hidden the device stays closed for other programs, and the
// control thread polls whether one is attached, so plugging one in shows up within a second.
//
// Sweeps feed a PersistenceHistogram, which the render thread reads with CopyPersistence.
class SweepSession final : private ISweepSink
{
public:
	// Most bins a sweep may have: it becomes the width of the persistence texture, and a finer resolution than this
	// on a 1.2 GHz band is more than any window can show.
	static constexpr int kMaxBinCount = 4096;

	// onChange is called, from the control or streaming thread, whenever there is something new to draw.
	SweepSession(ISpectrumScanner& scanner, std::function<void()> onChange);
	~SweepSession() override;

	SweepSession(const SweepSession&) = delete;
	SweepSession& operator=(const SweepSession&) = delete;

	// Starts the control thread. Kept out of the constructor so onChange isn't called before its target (the GUI
	// event loop) exists.
	void Start();
	// Stops sweeping, closes the device and joins the control thread. Idempotent.
	void Stop();

	void SetActive(bool active);
	void SetRunning(bool running);
	void SetBand(wifi::Band band);
	void SetBandSettings(wifi::Band band, const BandSettings& settings);

	[[nodiscard]] bool IsRunning() const;
	[[nodiscard]] BandSettings GetBandSettings(wifi::Band band) const;
	[[nodiscard]] SessionStatus GetStatus() const;
	[[nodiscard]] const DeviceLimits& Limits() const noexcept { return _scanner.GetLimits(); }

	// The band's channel span, widened to whole tuning steps: what a sweep of the band covers
	[[nodiscard]] wifi::FrequencyRange SweepRangeOf(wifi::Band band) const;
	[[nodiscard]] int StepCountOf(wifi::Band band) const;
	// Bins of one sweep of the band at this FFT length
	[[nodiscard]] int BinCountOf(wifi::Band band, int fftSize) const;

	[[nodiscard]] BandSettings DefaultBandSettings(wifi::Band band) const;

	void CopyPersistence(PersistenceSnapshot& snapshot) const { _persistence.CopySnapshot(snapshot); }
	[[nodiscard]] float SweepsPerSecond() const { return _persistence.SweepsPerSecond(); }

private:
	// What the render thread asked for
	struct DesiredState
	{
		bool active{false};
		bool running{true};
		wifi::Band band{wifi::Band::GHz2_4};
		std::array<BandSettings, 3> bands;
		// Bumped on every change, so the control thread wakes for it
		uint64_t revision{0};
	};

	// What the control thread last applied to the device
	struct AppliedState
	{
		bool sweeping{false};
		SweepSettings sweep;
		ReceiverSettings receiver;
		int historySweeps{0};
	};

	void OnSweepStarted(const SweepGrid& grid) override;
	void OnTuning(const TuningCapture& capture) override;
	void OnSweepFinished() override;

	void ControlLoop(std::stop_token stopToken);
	// One pass bringing the device in line with the desired state
	void Reconcile(const DesiredState& desired);
	void StopAndClose();
	// Polls the scanner's stream counters into _streamStats
	void UpdateStreamStats();
	void Publish(DeviceState state, std::string lastError = {});

	ISpectrumScanner& _scanner;
	std::function<void()> _onChange;
	PersistenceHistogram _persistence;

	// Guards _desired and _status
	mutable std::mutex _mutex;
	std::condition_variable_any _wake;
	DesiredState _desired;
	SessionStatus _status;

	// Only the control thread touches these
	AppliedState _applied;
	// The desired-state revision whose sweep failed to start. It isn't retried on every poll, because a cause like
	// old firmware would fail the same way each time.
	std::optional<uint64_t> _failedStartRevision;
	StreamStats _streamStats;
	utils::RateMeter _streamCpuRate;
	utils::RateMeter _blockRate;

	// Declared last so it is destroyed first: it stops and joins before the state it uses is torn down.
	std::jthread _controlThread;
};

} // namespace rf
