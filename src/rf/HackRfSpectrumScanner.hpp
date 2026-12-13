// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "ISpectrumScanner.hpp"
#include "SweepAssembler.hpp"
#include <memory>
#include <mutex>

struct hackrf_device;

namespace rf
{

// ISpectrumScanner on a HackRF through libhackrf's sweep mode, the method hackrf_sweep uses: the firmware steps the
// tuner across the range in 20 MHz steps on its own and streams tagged sample blocks, so a whole band is covered
// many times a second.
class HackRfSpectrumScanner final : public ISpectrumScanner
{
public:
	HackRfSpectrumScanner();
	~HackRfSpectrumScanner() override;

	HackRfSpectrumScanner(const HackRfSpectrumScanner&) = delete;
	HackRfSpectrumScanner& operator=(const HackRfSpectrumScanner&) = delete;

	[[nodiscard]] bool IsDevicePresent() override;
	bool Open() override;
	void Close() override;
	[[nodiscard]] bool IsOpen() const noexcept override { return _device != nullptr; }
	[[nodiscard]] std::optional<DeviceInfo> GetDeviceInfo() const override { return _deviceInfo; }
	[[nodiscard]] const DeviceLimits& GetLimits() const noexcept override;
	bool StartSweep(const SweepSettings& sweep, const ReceiverSettings& receiver, ISweepSink& sink) override;
	void StopSweep() override;
	bool ApplyReceiverSettings(const ReceiverSettings& receiver) override;
	[[nodiscard]] bool IsStreaming() override;
	[[nodiscard]] StreamCounters GetStreamCounters() override;
	[[nodiscard]] const std::string& GetLastError() const noexcept override { return _lastError; }

private:
	// Decodes one USB transfer of sweep blocks. Runs on libhackrf's streaming thread, called through the C callback
	// StartSweep registers.
	int ProcessTransfer(std::span<const uint8_t> transfer);

	// The device's shortfall counter, when its firmware has one
	[[nodiscard]] std::optional<uint32_t> ReadShortfalls();

	// Reads the board name, firmware version and serial number of the open device
	[[nodiscard]] DeviceInfo ReadDeviceInfo();

	// Stores "<what>: <libhackrf error name>" in _lastError when result is an error. Returns true on success.
	bool Check(int result, const char* what);

	// hackrf_init succeeded; every other call needs it
	bool _libraryReady{false};
	hackrf_device* _device{nullptr};
	std::optional<DeviceInfo> _deviceInfo;
	// The open device's firmware USB API version, e.g. 0x0107; sweep mode needs a recent one
	uint16_t _usbApiVersion{0};
	std::string _lastError;

	// Guards _sink, _assembler and the sweep's CPU times, which the streaming thread uses: StopSweep clears the sink under it, so no
	// callback can still be inside the sink once StopSweep returns.
	std::mutex _streamMutex;
	ISweepSink* _sink{nullptr};
	std::unique_ptr<SweepAssembler> _assembler;
	// The streaming thread's CPU time at the sweep's first transfer, and how much it used since, as of its last one
	std::optional<uint64_t> _sweepStartCpuNs;
	uint64_t _sweepCpuNs{0};
	// Device shortfalls already counted before this sweep started: the firmware counts them from power-up
	std::optional<uint32_t> _sweepStartShortfalls;
};

} // namespace rf
