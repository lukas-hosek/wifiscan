// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "wifi/ChannelPlan.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace rf
{

// The receive chain. All of it can change while a sweep runs.
struct ReceiverSettings
{
	bool rfAmp{false};
	int lnaGainDb{32};
	int vgaGainDb{20};
	// 0 = auto: the filter follows the sample rate
	uint32_t basebandFilterHz{0};
	// Puts DC on the antenna port to power an active antenna or LNA
	bool antennaPower{false};

	bool operator==(const ReceiverSettings&) const = default;
};

// How finely a sweep samples the spectrum. Changing it restarts the sweep.
struct SweepResolution
{
	// Dwell per tuning step, in device blocks (DeviceLimits::samplesPerBlock samples each)
	int blocksPerStep{1};
	// FFT length; the bin width is sampleRateHz / fftSize
	int fftSize{44};

	bool operator==(const SweepResolution&) const = default;
};

// One sweep request: the range, rounded to whole tuning steps, and its resolution
struct SweepSettings
{
	wifi::FrequencyRange rangeMhz{};
	SweepResolution resolution;

	bool operator==(const SweepSettings&) const = default;
};

// Everything the Spectrum+RF mode remembers for one band. A good resolution differs between a 100 MHz band and a
// 1.2 GHz one, so each band keeps its own.
struct BandSettings
{
	ReceiverSettings receiver;
	SweepResolution resolution;
	// Persistence window, in sweeps
	int historySweeps{500};

	bool operator==(const BandSettings&) const = default;
};

// The attached device as it identifies itself
struct DeviceInfo
{
	std::string boardName;
	std::string firmwareVersion;
	// The last 8 hex digits of the serial number, enough to tell two devices apart
	std::string serialSuffix;
};

// Cumulative counts of a running sweep's data stream, from its start. The caller turns them into rates.
struct StreamCounters
{
	// Sample blocks that arrived, and blocks of the sweep pattern that never did
	uint64_t blocksReceived{0};
	uint64_t blocksDropped{0};
	// CPU time of the thread that decodes the stream (FFTs and persistence), for its load
	uint64_t streamThreadCpuNs{0};
	// Times the device's sample buffer overflowed because the host didn't drain it in time; nullopt when the
	// firmware can't report it
	std::optional<uint32_t> deviceShortfalls;
};

// What a device can do. The settings dialog builds its controls from these instead of hard-coding one device's
// ranges.
struct DeviceLimits
{
	int lnaMaxDb;
	int lnaStepDb;
	int vgaMaxDb;
	int vgaStepDb;
	std::span<const uint32_t> basebandFiltersHz;
	// Above this the device is outside its rated range and its gain falls away
	uint32_t ratedMaxMhz;
	uint32_t sampleRateHz;
	// Width of one tuning step; a sweep covers a whole number of them
	uint32_t stepMhz;
	uint32_t samplesPerBlock;
	// The FFT lengths and dwell stops the device's sweep supports, ascending
	std::span<const int> fftSizes;
	std::span<const int> blocksPerStepStops;
};

// The bin grid every tuning of a sweep is placed on: columnCount bins of binWidthHz, from lowHz upwards
struct SweepGrid
{
	uint64_t lowHz{0};
	double binWidthHz{0.0};
	int columnCount{0};

	bool operator==(const SweepGrid&) const = default;
};

// Every FFT one tuning captured, placed on the sweep's grid. The tunings of a pass overlap, so a grid column can be
// covered by FFTs of more than one tuning.
struct TuningCapture
{
	// Grid column of each FFT's lowest bin. It can lie outside the grid; the bins beyond the grid's edges are dropped.
	std::ptrdiff_t firstColumn{0};
	int binsPerFft{0};
	// fftCount × binsPerFft powers in dBFS, each FFT from its lowest frequency upwards. NaN where a bin carries no
	// usable data (the tuning's DC); another tuning covers that column.
	std::span<const float> powersDbfs;
};

} // namespace rf
