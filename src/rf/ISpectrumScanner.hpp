// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "SpectrumTypes.hpp"
#include <optional>
#include <string>

namespace rf
{

// Receives the sweeps of a running ISpectrumScanner
class ISweepSink
{
public:
	virtual ~ISweepSink() = default;

	// Called once per completed sweep, on the scanner's streaming thread. It must return quickly: the device keeps
	// streaming while it runs.
	virtual void OnSweep(const Sweep& sweep) = 0;
};

// An SDR that sweeps a frequency range and reports power per bin.
//
// Every call except GetLimits may block on USB I/O, so callers keep them off the render thread (SweepSession runs
// them on its control thread). GetLimits returns constant data and is safe from any thread.
class ISpectrumScanner
{
public:
	virtual ~ISpectrumScanner() = default;

	// True when a device is attached, whether or not this scanner has it open. Doesn't open it.
	[[nodiscard]] virtual bool IsDevicePresent() = 0;

	// Opens the first attached device. Returns false when none is attached or it can't be opened.
	virtual bool Open() = 0;

	// Stops any sweep and releases the device, so other programs can use it
	virtual void Close() = 0;

	[[nodiscard]] virtual bool IsOpen() const noexcept = 0;

	// The open device's identity; nullopt while none is open
	[[nodiscard]] virtual std::optional<DeviceInfo> GetDeviceInfo() const = 0;

	[[nodiscard]] virtual const DeviceLimits& GetLimits() const noexcept = 0;

	// Configures the receiver and starts sweeping; each completed sweep goes to sink until StopSweep. The sink must
	// outlive the sweep.
	virtual bool StartSweep(const SweepSettings& sweep, const ReceiverSettings& receiver, ISweepSink& sink) = 0;

	// Stops sweeping. Once it returns, the sink is no longer called.
	virtual void StopSweep() = 0;

	// Applies receiver settings to the open device without restarting a running sweep
	virtual bool ApplyReceiverSettings(const ReceiverSettings& receiver) = 0;

	// True while a started sweep is still delivering data; false once the device stopped, e.g. after an unplug
	[[nodiscard]] virtual bool IsStreaming() = 0;

	// Human-readable description of the last error, or empty string if none
	[[nodiscard]] virtual const std::string& GetLastError() const noexcept = 0;
};

} // namespace rf
