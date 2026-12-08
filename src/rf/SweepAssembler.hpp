// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "Fft.hpp"
#include "ISpectrumScanner.hpp"
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rf
{

// Turns the block stream of a HackRF sweep into whole-band sweeps, using the same bin selection as hackrf_sweep.
//
// The device tunes step by step in interleaved mode: every 20 MHz step is captured as two tunings 5 MHz apart.
// Unlike hackrf_sweep, which crops each tuning to two 5 MHz slices, the whole FFT is kept: the first tunings of all
// steps tile one trace and the second tunings another, so neighbouring captures overlap.
//
// Holds no device handle, so it can also be driven with recorded or synthetic blocks.
class SweepAssembler
{
public:
	// One sweep block: a 10-byte frequency header (0x7F 0x7F, then the tuned frequency as a little-endian uint64 in
	// Hz) followed by interleaved int8 I/Q samples. libhackrf's BYTES_PER_BLOCK.
	static constexpr size_t kBlockBytes = 16384;

	SweepAssembler(const SweepSettings& settings, uint32_t sampleRateHz);

	// Decodes one transfer of whole blocks and hands every sweep it completes to sink
	void Feed(std::span<const uint8_t> transfer, ISweepSink& sink);

	[[nodiscard]] size_t BinCount() const noexcept { return _sweep.tracesDbfs.front().size(); }

private:
	// The tuned frequency in Hz, or nullopt when the block has no header (hackrf_sweep skips those too)
	[[nodiscard]] static std::optional<uint64_t> HeaderFrequencyOf(std::span<const uint8_t> block);

	// Adds the power spectrum of the block's last fftSize samples: the earlier ones may still carry the retune.
	void AccumulateBlock(std::span<const uint8_t> block);

	// Writes the current tuning's spectrum, averaged over its blocks, into its trace
	void FinishTuning();

	// Marks every bin of the sweep as not captured yet
	void ClearSweep();

	uint64_t _lowHz;
	WindowedFft _fft;
	// Scratch for one block's FFT
	std::vector<float> _blockPower;
	// Linear power summed over the blocks of the current tuning, which a dwell of more than one block repeats
	std::vector<float> _tuningPowerSum;
	int _tuningBlockCount{0};
	std::optional<uint64_t> _tuningHz;
	// Data before the first pass over the range's start is a partial sweep and is dropped
	bool _sweepStarted{false};
	Sweep _sweep;
};

} // namespace rf
