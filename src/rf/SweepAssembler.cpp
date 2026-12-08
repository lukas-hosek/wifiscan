// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SweepAssembler.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>

namespace rf
{

namespace
{

constexpr uint64_t kHzPerMhz = 1'000'000;
constexpr size_t kHeaderBytes = 10;
// Floor for log10, far below anything an 8-bit receiver can report
constexpr float kMinLinearPower = 1e-20f;

float ToDbfs(float linearPower) { return 10.0f * std::log10(std::max(linearPower, kMinLinearPower)); }

} // namespace

SweepAssembler::SweepAssembler(const SweepSettings& settings, uint32_t sampleRateHz)
	: _lowHz(static_cast<uint64_t>(settings.rangeMhz.lowMhz) * kHzPerMhz),
	  _fft(static_cast<size_t>(settings.resolution.fftSize)),
	  _blockPower(static_cast<size_t>(settings.resolution.fftSize)),
	  _tuningPowerSum(static_cast<size_t>(settings.resolution.fftSize))
{
	uint64_t highHz = static_cast<uint64_t>(settings.rangeMhz.highMhz) * kHzPerMhz;
	_sweep.lowHz = _lowHz;
	_sweep.binWidthHz = static_cast<double>(sampleRateHz) / settings.resolution.fftSize;
	auto binCount = static_cast<size_t>(std::llround(static_cast<double>(highHz - _lowHz) / _sweep.binWidthHz));
	for (std::vector<float>& trace : _sweep.tracesDbfs)
		trace.resize(binCount);
	ClearSweep();
}

void SweepAssembler::ClearSweep()
{
	for (std::vector<float>& trace : _sweep.tracesDbfs)
		std::fill(trace.begin(), trace.end(), std::numeric_limits<float>::quiet_NaN());
}

std::optional<uint64_t> SweepAssembler::HeaderFrequencyOf(std::span<const uint8_t> block)
{
	if (block[0] != 0x7F || block[1] != 0x7F)
		return std::nullopt;
	uint64_t frequency = 0;
	for (size_t i = 0; i < sizeof(uint64_t); ++i)
		frequency |= static_cast<uint64_t>(block[2 + i]) << (8 * i);
	return frequency;
}

void SweepAssembler::Feed(std::span<const uint8_t> transfer, ISweepSink& sink)
{
	for (size_t offset = 0; offset + kBlockBytes <= transfer.size(); offset += kBlockBytes)
	{
		std::span<const uint8_t> block = transfer.subspan(offset, kBlockBytes);
		std::optional<uint64_t> frequency = HeaderFrequencyOf(block);
		if (!frequency)
			continue;

		// A new frequency starts a new tuning step. Consecutive blocks of one step (a longer dwell) carry the same
		// frequency, so testing for a change rather than for the range start, as hackrf_sweep does, keeps a long
		// dwell from ending the sweep on every block of its first step.
		if (frequency != _tuningHz)
		{
			FinishTuning();
			if (*frequency == _lowHz)
			{
				if (_sweepStarted)
				{
					sink.OnSweep(_sweep);
					ClearSweep();
				}
				_sweepStarted = true;
			}
			_tuningHz = frequency;
			_tuningBlockCount = 0;
			std::fill(_tuningPowerSum.begin(), _tuningPowerSum.end(), 0.0f);
		}

		if (_sweepStarted)
			AccumulateBlock(block);
	}
}

void SweepAssembler::AccumulateBlock(std::span<const uint8_t> block)
{
	size_t fftSize = _fft.Size();
	std::span<const uint8_t> tail = block.subspan(kBlockBytes - 2 * fftSize);
	_fft.ComputePower(std::span<const int8_t>(reinterpret_cast<const int8_t*>(tail.data()), tail.size()), _blockPower);
	for (size_t i = 0; i < fftSize; ++i)
		_tuningPowerSum[i] += _blockPower[i];
	++_tuningBlockCount;
}

void SweepAssembler::FinishTuning()
{
	if (_tuningBlockCount == 0 || !_tuningHz || *_tuningHz < _lowHz)
		return;

	auto fftSize = static_cast<std::ptrdiff_t>(_fft.Size());
	auto firstBin = static_cast<std::ptrdiff_t>(
		std::llround(static_cast<double>(*_tuningHz - _lowHz) / _sweep.binWidthHz));
	// Where the tuned centre lands in the sweep, with the same bin alignment as hackrf_sweep. The header frequency is
	// the centre minus the sweep offset (3/8 of the rate).
	std::ptrdiff_t centreBin = firstBin + fftSize - 1 - (fftSize * 5) / 8;
	// A step's first tuning starts on a multiple of fftSize bins, its second a quarter of that later
	std::vector<float>& trace = _sweep.tracesDbfs[firstBin % fftSize == 0 ? 0 : 1];
	// The DC spike and its window leakage. The coarsest FFT can only spare the centre bin.
	std::ptrdiff_t dcHalfWidth = std::min<std::ptrdiff_t>(1, fftSize / 4 - 1);
	float blockCount = static_cast<float>(_tuningBlockCount);
	auto powerAt = [&](std::ptrdiff_t offset)
	{ return _tuningPowerSum[static_cast<size_t>((offset + fftSize) % fftSize)] / blockCount; };

	// Everything the FFT saw, filter roll-off included. Offsets are from the tuned centre; negative ones are in the
	// upper half of the FFT.
	for (std::ptrdiff_t offset = -fftSize / 2; offset < fftSize / 2; ++offset)
	{
		std::ptrdiff_t sweepBin = centreBin + offset;
		if (sweepBin < 0 || sweepBin >= static_cast<std::ptrdiff_t>(trace.size()))
			continue;
		// A DC bin copies the nearest clean bin on its side. Leaving it empty would cut a slit into the capture, and an
		// average of both sides would fluctuate less than real bins, which reads as a raised line in the histogram.
		std::ptrdiff_t source = offset;
		if (std::abs(offset) <= dcHalfWidth)
			source = offset < 0 ? -dcHalfWidth - 1 : dcHalfWidth + 1;
		trace[static_cast<size_t>(sweepBin)] = ToDbfs(powerAt(source));
	}
}

} // namespace rf
