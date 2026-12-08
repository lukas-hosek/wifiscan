// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SweepAssembler.hpp"
#include <algorithm>
#include <cmath>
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
	_sweep.powerDbfs.assign(binCount, std::numeric_limits<float>::quiet_NaN());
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
					std::fill(
						_sweep.powerDbfs.begin(), _sweep.powerDbfs.end(), std::numeric_limits<float>::quiet_NaN());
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

	size_t fftSize = _fft.Size();
	size_t sliceBins = fftSize / 4;
	auto firstBin = static_cast<size_t>(std::llround(static_cast<double>(*_tuningHz - _lowHz) / _sweep.binWidthHz));
	float blockCount = static_cast<float>(_tuningBlockCount);

	// hackrf_sweep's slices: FFT bins from 1 + 5N/8 cover [f, f + rate/4], bins from 1 + N/8 cover
	// [f + rate/2, f + 3 rate/4]. f, the frequency in the block header, is the tuned centre minus the sweep offset
	// (3/8 of the rate), so the slices sit 2.5 to 7.5 MHz either side of the centre.
	auto writeSlice = [&](size_t firstFftBin, size_t firstSweepBin)
	{
		for (size_t i = 0; i < sliceBins; ++i)
		{
			size_t sweepBin = firstSweepBin + i;
			if (sweepBin < _sweep.powerDbfs.size())
				_sweep.powerDbfs[sweepBin] = ToDbfs(_tuningPowerSum[firstFftBin + i] / blockCount);
		}
	};
	writeSlice(1 + (fftSize * 5) / 8, firstBin);
	writeSlice(1 + fftSize / 8, firstBin + 2 * sliceBins);
}

} // namespace rf
