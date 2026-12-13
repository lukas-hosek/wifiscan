// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SweepAssembler.hpp"
#include <algorithm>
#include <cassert>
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
constexpr size_t kBytesPerSample = 2;
// Floor for log10, far below anything an 8-bit receiver can report
constexpr float kMinLinearPower = 1e-20f;
// Interleaved sweep mode captures every step at two tunings
constexpr uint64_t kTuningsPerStep = 2;

float ToDbfs(float linearPower) { return 10.0f * std::log10(std::max(linearPower, kMinLinearPower)); }

} // namespace

SweepAssembler::SweepAssembler(const SweepSettings& settings, uint32_t sampleRateHz)
	: _fft(static_cast<size_t>(settings.resolution.fftSize)),
	  _fftsPerBlock((kBlockBytes - kHeaderBytes) / kBytesPerSample / static_cast<size_t>(settings.resolution.fftSize)),
	  _fftPower(static_cast<size_t>(settings.resolution.fftSize)),
	  // The sweep offset is 3/8 of the rate, 3N/8 bins; the bins wholly inside it reach half a bin less. Exact because
	  // N is an odd multiple of 4: the outermost kept bin then ends right on the step edge.
	  _keptHalfWidth((3 * static_cast<std::ptrdiff_t>(settings.resolution.fftSize) - 4) / 8),
	  // The DC spike and its window leakage. The coarsest FFT can only spare the centre bin.
	  _dcHalfWidth(std::min<std::ptrdiff_t>(1, settings.resolution.fftSize / 4 - 1)),
	  _blocksPerTuning(static_cast<uint64_t>(settings.resolution.blocksPerStep)),
	  // Every step is one sample rate wide
	  _tuningsPerPass(kTuningsPerStep * (settings.rangeMhz.highMhz - settings.rangeMhz.lowMhz) * kHzPerMhz /
		  sampleRateHz)
{
	// The centre column and the kept span are only exact for odd multiples of 4, the FFT sizes hackrf_sweep allows:
	// only then do the FFT bins line up with the grid, which starts on a step edge.
	assert(settings.resolution.fftSize % 8 == 4);

	uint64_t lowHz = static_cast<uint64_t>(settings.rangeMhz.lowMhz) * kHzPerMhz;
	uint64_t highHz = static_cast<uint64_t>(settings.rangeMhz.highMhz) * kHzPerMhz;
	_grid.lowHz = lowHz;
	_grid.binWidthHz = static_cast<double>(sampleRateHz) / settings.resolution.fftSize;
	_grid.columnCount = static_cast<int>(std::llround(static_cast<double>(highHz - lowHz) / _grid.binWidthHz));
	_tuningPowersDbfs.reserve(static_cast<size_t>(settings.resolution.blocksPerStep) * _fftsPerBlock * KeptBinCount());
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
		++_blocksReceived;

		// A new frequency starts a new tuning step. Consecutive blocks of one step (a longer dwell) carry the same
		// frequency, so testing for a change rather than for the range start, as hackrf_sweep does, keeps a long
		// dwell from ending the sweep on every block of its first step.
		if (frequency != _tuningHz)
		{
			CountTuningDrops();
			FinishTuning(sink);
			// Within a pass the tunings only climb, so a lower one means the device wrapped to the range start, even
			// when USB dropped the blocks of the start itself.
			bool passStarts = *frequency == _grid.lowHz || (_tuningHz && *frequency < *_tuningHz);
			if (passStarts)
			{
				if (_sweepStarted)
				{
					CountPassDrops();
					sink.OnSweepFinished();
				}
				sink.OnSweepStarted(_grid);
				_sweepStarted = true;
			}
			_tuningHz = frequency;
		}

		if (_sweepStarted)
		{
			++_tuningBlocks;
			CaptureBlock(block);
		}
	}
}

void SweepAssembler::CountTuningDrops()
{
	if (_tuningBlocks == 0)
		return;
	if (_tuningBlocks < _blocksPerTuning)
		_blocksDropped += _blocksPerTuning - _tuningBlocks;
	++_passTunings;
	_tuningBlocks = 0;
}

void SweepAssembler::CountPassDrops()
{
	// Whole tunings lost to USB leave no trace but a pass that is short of them
	if (_passTunings < _tuningsPerPass)
		_blocksDropped += (_tuningsPerPass - _passTunings) * _blocksPerTuning;
	_passTunings = 0;
}

void SweepAssembler::CaptureBlock(std::span<const uint8_t> block)
{
	size_t fftSize = _fft.Size();
	// The FFTs end with the block, the same end hackrf_sweep reads from; the leftover samples sit after the header.
	size_t firstSample = kBlockBytes / kBytesPerSample - _fftsPerBlock * fftSize;
	for (size_t fft = 0; fft < _fftsPerBlock; ++fft)
	{
		std::span<const uint8_t> samples =
			block.subspan((firstSample + fft * fftSize) * kBytesPerSample, fftSize * kBytesPerSample);
		_fft.ComputePower(
			std::span<const int8_t>(reinterpret_cast<const int8_t*>(samples.data()), samples.size()), _fftPower);
		AppendKeptBins();
	}
}

void SweepAssembler::AppendKeptBins()
{
	auto fftSize = static_cast<std::ptrdiff_t>(_fft.Size());
	// Offsets are from the tuned centre; negative ones are in the upper half of the FFT.
	for (std::ptrdiff_t offset = -_keptHalfWidth; offset <= _keptHalfWidth; ++offset)
	{
		// The DC bins are left out rather than patched from a neighbour, which at coarse bins would copy a signal
		// megahertz away. The step's other tuning covers them cleanly, 5 MHz from its own centre.
		if (std::abs(offset) <= _dcHalfWidth)
			_tuningPowersDbfs.push_back(std::numeric_limits<float>::quiet_NaN());
		else
			_tuningPowersDbfs.push_back(ToDbfs(_fftPower[static_cast<size_t>((offset + fftSize) % fftSize)]));
	}
}

void SweepAssembler::FinishTuning(ISweepSink& sink)
{
	if (_tuningPowersDbfs.empty() || !_tuningHz || *_tuningHz < _grid.lowHz)
	{
		_tuningPowersDbfs.clear();
		return;
	}

	auto fftSize = static_cast<std::ptrdiff_t>(_fft.Size());
	auto firstBin =
		static_cast<std::ptrdiff_t>(std::llround(static_cast<double>(*_tuningHz - _grid.lowHz) / _grid.binWidthHz));
	// Where the tuned centre lands on the grid, with the same bin alignment as hackrf_sweep. The header frequency is
	// the centre minus the sweep offset (3/8 of the rate).
	std::ptrdiff_t centreColumn = firstBin + fftSize - 1 - (fftSize * 5) / 8;

	sink.OnTuning(TuningCapture{centreColumn - _keptHalfWidth, KeptBinCount(), _tuningPowersDbfs});
	_tuningPowersDbfs.clear();
}

} // namespace rf
