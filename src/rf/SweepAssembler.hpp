// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "Fft.hpp"
#include "ISpectrumScanner.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rf
{

// Turns the block stream of a HackRF sweep into per-tuning FFT captures on the sweep's bin grid.
//
// The device tunes step by step in interleaved mode: every 20 MHz step is captured as two tunings 5 MHz apart, centred
// 7.5 and 12.5 MHz above the step's start. FFT bins land on the grid with the same alignment as hackrf_sweep. Each FFT
// keeps only the ±7.5 MHz the baseband filter passes flat, without its DC bins: beyond that the filter rolls off and
// aliases fold back in, and the bin at ±10 MHz can't tell the two sides apart. The two tunings still cover the whole
// step, each filling the other's DC gap.
//
// Nothing is averaged: every block is cut into as many FFTs as it holds, and each is passed on. Short bursts then keep
// their full level instead of being averaged into the noise, and the persistence view shows how often each level
// occurs.
//
// Holds no device handle, so it can also be driven with recorded or synthetic blocks.
class SweepAssembler
{
public:
	// One sweep block: a 10-byte frequency header (0x7F 0x7F, then the tuned frequency as a little-endian uint64 in
	// Hz) followed by interleaved int8 I/Q samples. libhackrf's BYTES_PER_BLOCK.
	static constexpr size_t kBlockBytes = 16384;

	SweepAssembler(const SweepSettings& settings, uint32_t sampleRateHz);

	// Decodes one transfer of whole blocks and streams the tunings and sweep boundaries it completes to sink
	void Feed(std::span<const uint8_t> transfer, ISweepSink& sink);

	// Blocks with a header, since construction
	[[nodiscard]] uint64_t BlocksReceived() const noexcept { return _blocksReceived; }
	// Blocks the sweep pattern says should have arrived in the passes so far but didn't: short tunings and missing
	// ones. Counted from the first whole pass on.
	[[nodiscard]] uint64_t BlocksDropped() const noexcept { return _blocksDropped; }

private:
	// The tuned frequency in Hz, or nullopt when the block has no header (hackrf_sweep skips those too)
	[[nodiscard]] static std::optional<uint64_t> HeaderFrequencyOf(std::span<const uint8_t> block);

	// Appends the power spectra of all FFTs the block holds to the current tuning
	void CaptureBlock(std::span<const uint8_t> block);

	// Appends the kept bins of _fftPower to the current tuning in ascending frequency, NaN for the DC bins
	void AppendKeptBins();

	// Bins of each FFT passed on: the centre and _keptHalfWidth either side
	[[nodiscard]] int KeptBinCount() const noexcept { return static_cast<int>(2 * _keptHalfWidth + 1); }

	// Hands the current tuning's FFTs to sink and starts an empty one
	void FinishTuning(ISweepSink& sink);

	// Counts the blocks the finished tuning, or the finished pass, came short of
	void CountTuningDrops();
	void CountPassDrops();

	SweepGrid _grid;
	WindowedFft _fft;
	// FFTs that fit side by side in a block's samples after the header. All of them are usable: the firmware discards
	// two blocks' worth of samples after every block and retunes during that gap (usb_api_sweep.c), so a block holds
	// no retune transient, whatever hackrf_sweep's use of only its last fftSize samples suggests.
	size_t _fftsPerBlock;
	// Scratch for one FFT, in FFT order
	std::vector<float> _fftPower;
	// Bins either side of the centre that lie within the sweep offset (±7.5 MHz), which the baseband filter passes flat
	std::ptrdiff_t _keptHalfWidth;
	// Bins either side of the centre that carry the DC spike
	std::ptrdiff_t _dcHalfWidth;
	// The kept bins of every FFT of the current tuning in dBFS, back to back, each FFT in ascending frequency
	std::vector<float> _tuningPowersDbfs;
	std::optional<uint64_t> _tuningHz;
	// Data before the first pass over the range's start is a partial sweep and is dropped
	bool _sweepStarted{false};

	// The sweep pattern: every step is captured as two interleaved tunings of blocksPerStep blocks each
	uint64_t _blocksPerTuning;
	uint64_t _tuningsPerPass;
	// Of the current tuning and pass, counted once the first pass started
	uint64_t _tuningBlocks{0};
	uint64_t _passTunings{0};
	uint64_t _blocksReceived{0};
	uint64_t _blocksDropped{0};
};

} // namespace rf
