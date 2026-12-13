// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "HackRfSpectrumScanner.hpp"
#include <algorithm>
#include <array>
#include <ctime>
#include <fmt/format.h>
#include <libhackrf/hackrf.h>

namespace rf
{

namespace
{

static_assert(SweepAssembler::kBlockBytes == BYTES_PER_BLOCK, "SweepAssembler must match libhackrf's block size");

// hackrf_sweep's fixed sweep geometry: 20 Msps, one 20 MHz step per pair of interleaved tunings, tuned 7.5 MHz
// (3/8 of the rate) above the step's start.
constexpr uint32_t kSampleRateHz = 20'000'000;
constexpr uint32_t kStepMhz = 20;
constexpr uint32_t kSweepOffsetHz = 7'500'000;

// hackrf_start_rx_sweep refuses firmware below this USB API version, and older firmware's sweep doesn't work with
// this libhackrf either, so it is checked up front for a clearer message.
constexpr uint16_t kMinSweepUsbApi = 0x0104;
// hackrf_get_m0_state, which reports buffer shortfalls, needs this USB API version
constexpr uint16_t kMinM0StateUsbApi = 0x0106;

// The MAX2837's baseband filter settings, as libhackrf lists them
constexpr std::array<uint32_t, 16> kBasebandFiltersHz{1'750'000, 2'500'000, 3'500'000, 5'000'000, 5'500'000, 6'000'000,
	7'000'000, 8'000'000, 9'000'000, 10'000'000, 12'000'000, 14'000'000, 15'000'000, 20'000'000, 24'000'000,
	28'000'000};

// Odd multiples of 4 only, as hackrf_sweep requires.
// 4 gives 5 MHz bins, 644 about 31 kHz; hackrf_sweep goes down to 8180 (2.4 kHz), but the persistence view caps
// the bin count long before that.
constexpr std::array<int, 8> kFftSizes{4, 12, 20, 44, 84, 164, 324, 644};
constexpr bool IsOddMultipleOf4(int fftSize) { return fftSize % 8 == 4; }
static_assert(std::ranges::all_of(kFftSizes, IsOddMultipleOf4),
	"SweepAssembler places FFT bins on the sweep grid exactly only for odd multiples of 4");

// Dwell per step in blocks: hackrf_init_sweep takes a whole number of BYTES_PER_BLOCK per step, so the dwell grows
// in blocks of SAMPLES_PER_BLOCK samples (0.41 ms at 20 Msps).
constexpr std::array<int, 4> kBlocksPerStepStops{1, 2, 4, 8};

constexpr DeviceLimits kHackRfLimits{
	.lnaMaxDb = 40,
	.lnaStepDb = 8,
	.vgaMaxDb = 62,
	.vgaStepDb = 2,
	.basebandFiltersHz = kBasebandFiltersHz,
	// HackRF One's rated range ends at 6 GHz; it tunes higher, but its gain falls away
	.ratedMaxMhz = 6000,
	.sampleRateHz = kSampleRateHz,
	.stepMhz = kStepMhz,
	.samplesPerBlock = SAMPLES_PER_BLOCK,
	.fftSizes = kFftSizes,
	.blocksPerStepStops = kBlocksPerStepStops,
};

// Snaps a gain to the device's step and range, as the LNA and VGA only take multiples of their step
int SnapGain(int gainDb, int maxDb, int stepDb) { return std::clamp(gainDb, 0, maxDb) / stepDb * stepDb; }

uint64_t CurrentThreadCpuNs()
{
	timespec time{};
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
	return static_cast<uint64_t>(time.tv_sec) * 1'000'000'000u + static_cast<uint64_t>(time.tv_nsec);
}

} // namespace

HackRfSpectrumScanner::HackRfSpectrumScanner() { _libraryReady = Check(hackrf_init(), "Initialising libhackrf"); }

HackRfSpectrumScanner::~HackRfSpectrumScanner()
{
	Close();
	if (_libraryReady)
		hackrf_exit();
}

const DeviceLimits& HackRfSpectrumScanner::GetLimits() const noexcept { return kHackRfLimits; }

bool HackRfSpectrumScanner::Check(int result, const char* what)
{
	if (result == HACKRF_SUCCESS)
		return true;
	_lastError = fmt::format("{}: {}", what, hackrf_error_name(static_cast<hackrf_error>(result)));
	return false;
}

bool HackRfSpectrumScanner::IsDevicePresent()
{
	if (_device != nullptr)
		return true;
	if (!_libraryReady)
		return false;
	hackrf_device_list_t* list = hackrf_device_list();
	bool present = list != nullptr && list->devicecount > 0;
	if (list != nullptr)
		hackrf_device_list_free(list);
	return present;
}

bool HackRfSpectrumScanner::Open()
{
	if (_device != nullptr)
		return true;
	if (!_libraryReady)
		return false;

	hackrf_device* device = nullptr;
	if (!Check(hackrf_open(&device), "Opening the HackRF"))
		return false;
	_device = device;
	_deviceInfo = ReadDeviceInfo();
	if (hackrf_usb_api_version_read(_device, &_usbApiVersion) != HACKRF_SUCCESS)
		_usbApiVersion = 0;
	_lastError.clear();
	return true;
}

DeviceInfo HackRfSpectrumScanner::ReadDeviceInfo()
{
	DeviceInfo info;

	uint8_t boardId = BOARD_ID_UNDETECTED;
	if (hackrf_board_id_read(_device, &boardId) == HACKRF_SUCCESS)
		info.boardName = hackrf_board_id_name(static_cast<hackrf_board_id>(boardId));
	else
		info.boardName = "HackRF";

	std::array<char, 255> version{};
	if (hackrf_version_string_read(_device, version.data(), static_cast<uint8_t>(version.size() - 1)) == HACKRF_SUCCESS)
		info.firmwareVersion = version.data();

	read_partid_serialno_t partIdSerial{};
	if (hackrf_board_partid_serialno_read(_device, &partIdSerial) == HACKRF_SUCCESS)
		info.serialSuffix = fmt::format("{:08x}", partIdSerial.serial_no[3]);

	return info;
}

void HackRfSpectrumScanner::Close()
{
	if (_device == nullptr)
		return;
	StopSweep();
	hackrf_close(_device);
	_device = nullptr;
	_deviceInfo.reset();
	_usbApiVersion = 0;
}

bool HackRfSpectrumScanner::ApplyReceiverSettings(const ReceiverSettings& receiver)
{
	if (_device == nullptr)
	{
		_lastError = "No HackRF is open";
		return false;
	}

	// Auto: the widest filter that still rejects the aliases of a 20 Msps capture
	uint32_t filterHz = receiver.basebandFilterHz != 0 ? receiver.basebandFilterHz
													   : hackrf_compute_baseband_filter_bw(kSampleRateHz * 3 / 4);
	const DeviceLimits& limits = GetLimits();
	auto lna = static_cast<uint32_t>(SnapGain(receiver.lnaGainDb, limits.lnaMaxDb, limits.lnaStepDb));
	auto vga = static_cast<uint32_t>(SnapGain(receiver.vgaGainDb, limits.vgaMaxDb, limits.vgaStepDb));

	return Check(hackrf_set_baseband_filter_bandwidth(_device, filterHz), "Setting the baseband filter") &&
		Check(hackrf_set_lna_gain(_device, lna), "Setting the LNA gain") &&
		Check(hackrf_set_vga_gain(_device, vga), "Setting the VGA gain") &&
		Check(hackrf_set_amp_enable(_device, receiver.rfAmp ? 1 : 0), "Switching the RF amp") &&
		Check(hackrf_set_antenna_enable(_device, receiver.antennaPower ? 1 : 0), "Switching the antenna power");
}

bool HackRfSpectrumScanner::StartSweep(const SweepSettings& sweep, const ReceiverSettings& receiver, ISweepSink& sink)
{
	if (_device == nullptr)
	{
		_lastError = "No HackRF is open";
		return false;
	}
	StopSweep();

	if (_usbApiVersion < kMinSweepUsbApi)
	{
		_lastError = fmt::format("Firmware {} is too old for sweep mode (USB API {:x}.{:02x}, needs {:x}.{:02x})",
			_deviceInfo ? _deviceInfo->firmwareVersion : std::string("?"), _usbApiVersion >> 8, _usbApiVersion & 0xFF,
			kMinSweepUsbApi >> 8, kMinSweepUsbApi & 0xFF);
		return false;
	}

	if (!Check(hackrf_set_sample_rate_manual(_device, kSampleRateHz, 1), "Setting the sample rate") ||
		!ApplyReceiverSettings(receiver))
		return false;

	std::array<uint16_t, 2> frequenciesMhz{
		static_cast<uint16_t>(sweep.rangeMhz.lowMhz), static_cast<uint16_t>(sweep.rangeMhz.highMhz)};
	auto bytesPerStep = static_cast<uint32_t>(sweep.resolution.blocksPerStep) * BYTES_PER_BLOCK;
	if (!Check(hackrf_init_sweep(
				   _device, frequenciesMhz.data(), 1, bytesPerStep, kStepMhz * 1'000'000, kSweepOffsetHz, INTERLEAVED),
			"Configuring the sweep"))
		return false;

	{
		std::lock_guard lock(_streamMutex);
		_assembler = std::make_unique<SweepAssembler>(sweep, kSampleRateHz);
		_sink = &sink;
		_sweepStartCpuNs.reset();
		_sweepCpuNs = 0;
	}
	_sweepStartShortfalls = ReadShortfalls();

	// The C callback can't name hackrf_transfer in the header (it is a typedef of an anonymous struct), so the
	// trampoline lives here; rx_ctx is this instance.
	auto trampoline = [](hackrf_transfer* transfer) -> int
	{
		auto* scanner = static_cast<HackRfSpectrumScanner*>(transfer->rx_ctx);
		return scanner->ProcessTransfer(
			std::span<const uint8_t>(transfer->buffer, static_cast<size_t>(transfer->valid_length)));
	};
	if (!Check(hackrf_start_rx_sweep(_device, trampoline, this), "Starting the sweep"))
	{
		std::lock_guard lock(_streamMutex);
		_sink = nullptr;
		_assembler.reset();
		return false;
	}
	return true;
}

void HackRfSpectrumScanner::StopSweep()
{
	bool wasSweeping = false;
	{
		std::lock_guard lock(_streamMutex);
		wasSweeping = _sink != nullptr;
		_sink = nullptr;
		_assembler.reset();
	}
	// Outside the lock: stopping waits for the streaming thread, which may be blocked on that lock.
	if (wasSweeping && _device != nullptr)
		hackrf_stop_rx(_device);
}

bool HackRfSpectrumScanner::IsStreaming() { return _device != nullptr && hackrf_is_streaming(_device) == HACKRF_TRUE; }

int HackRfSpectrumScanner::ProcessTransfer(std::span<const uint8_t> transfer)
{
	std::lock_guard lock(_streamMutex);
	// A transfer can still arrive while StopSweep is shutting the stream down
	if (_sink == nullptr || _assembler == nullptr)
		return 0;
	// libusb's event thread runs the callbacks; its CPU time before the sweep's first transfer isn't the sweep's
	if (!_sweepStartCpuNs)
		_sweepStartCpuNs = CurrentThreadCpuNs();
	_assembler->Feed(transfer, *_sink);
	_sweepCpuNs = CurrentThreadCpuNs() - *_sweepStartCpuNs;
	return 0;
}

std::optional<uint32_t> HackRfSpectrumScanner::ReadShortfalls()
{
	if (_device == nullptr || _usbApiVersion < kMinM0StateUsbApi)
		return std::nullopt;
	hackrf_m0_state state{};
	if (hackrf_get_m0_state(_device, &state) != HACKRF_SUCCESS)
		return std::nullopt;
	return state.num_shortfalls;
}

StreamCounters HackRfSpectrumScanner::GetStreamCounters()
{
	StreamCounters counters;
	{
		std::lock_guard lock(_streamMutex);
		if (_assembler == nullptr)
			return counters;
		counters.blocksReceived = _assembler->BlocksReceived();
		counters.blocksDropped = _assembler->BlocksDropped();
		counters.streamThreadCpuNs = _sweepCpuNs;
	}
	std::optional<uint32_t> shortfalls = ReadShortfalls();
	if (shortfalls && _sweepStartShortfalls)
		counters.deviceShortfalls = *shortfalls - *_sweepStartShortfalls;
	return counters;
}

} // namespace rf
