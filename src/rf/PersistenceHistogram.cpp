// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "PersistenceHistogram.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace rf
{

namespace
{

// Weight of the newest interval in the average sweep interval: smooths out USB jitter within about a second
constexpr float kRateSmoothing = 0.05f;
// The slowest sweep (6 GHz band, longest dwell) takes well under this
constexpr float kMaxSweepIntervalSeconds = 2.0f;

} // namespace

PersistenceHistogram::PersistenceHistogram(int historySweeps) : _historySweeps(std::max(1, historySweeps)) {}

int PersistenceHistogram::LevelOf(float powerDbfs)
{
	// Level 0 is the 1 dB just below the top; anything stronger or weaker lands in the first or last row.
	float level = std::floor(kTopLevelDbfs - powerDbfs);
	return static_cast<int>(std::clamp(level, 0.0f, static_cast<float>(kLevelCount - 1)));
}

int PersistenceHistogram::ChunkSweepsLocked() const { return (_historySweeps + kChunkCount - 1) / kChunkCount; }

PersistenceHistogram::Chunk PersistenceHistogram::EmptyChunkLocked()
{
	if (_spareChunk)
	{
		Chunk chunk = std::move(*_spareChunk);
		_spareChunk.reset();
		std::fill(chunk.counts.begin(), chunk.counts.end(), 0);
		std::fill(chunk.columnHits.begin(), chunk.columnHits.end(), 0);
		chunk.sweeps = 0;
		return chunk;
	}
	auto columns = static_cast<size_t>(_grid.columnCount);
	return Chunk{std::vector<uint32_t>(columns * kLevelCount, 0), std::vector<uint32_t>(columns, 0), 0};
}

void PersistenceHistogram::DropExpiredChunksLocked()
{
	while (_chunks.size() > 1 && _windowSweeps - _chunks.front().sweeps >= _historySweeps)
	{
		Chunk& oldest = _chunks.front();
		for (size_t i = 0; i < _counts.size(); ++i)
			_counts[i] -= oldest.counts[i];
		for (size_t i = 0; i < _columnHits.size(); ++i)
			_columnHits[i] -= oldest.columnHits[i];
		_windowSweeps -= oldest.sweeps;
		_spareChunk = std::move(oldest);
		_chunks.pop_front();
	}
}

void PersistenceHistogram::OnSweepStarted(const SweepGrid& grid)
{
	std::lock_guard lock(_mutex);

	// A different grid means the sweep was reconfigured; the old counts no longer line up with its bins.
	if (grid != _grid)
	{
		ResetLocked();
		_grid = grid;
		_spareChunk.reset();
		_counts.assign(static_cast<size_t>(grid.columnCount) * kLevelCount, 0);
		_columnHits.assign(static_cast<size_t>(grid.columnCount), 0);
	}
	if (_chunks.empty())
		_chunks.push_back(EmptyChunkLocked());
}

void PersistenceHistogram::OnTuning(const TuningCapture& capture)
{
	std::lock_guard lock(_mutex);
	if (_chunks.empty() || capture.binsPerFft <= 0)
		return;

	// The FFT bins that fall on the grid
	auto bins = static_cast<std::ptrdiff_t>(capture.binsPerFft);
	std::ptrdiff_t firstBin = std::max<std::ptrdiff_t>(0, -capture.firstColumn);
	std::ptrdiff_t endBin = std::min<std::ptrdiff_t>(bins, _grid.columnCount - capture.firstColumn);
	if (firstBin >= endBin)
		return;

	Chunk& chunk = _chunks.back();
	size_t fftCount = capture.powersDbfs.size() / static_cast<size_t>(bins);
	for (size_t fft = 0; fft < fftCount; ++fft)
	{
		const float* powers = capture.powersDbfs.data() + fft * static_cast<size_t>(bins);
		for (std::ptrdiff_t bin = firstBin; bin < endBin; ++bin)
		{
			// A bin without data isn't a hit, and leaving it out of the column's hit count too keeps the column from
			// dimming
			if (std::isnan(powers[bin]))
				continue;
			size_t column = static_cast<size_t>(capture.firstColumn + bin);
			size_t index = column * kLevelCount + static_cast<size_t>(LevelOf(powers[bin]));
			++chunk.counts[index];
			++_counts[index];
			++chunk.columnHits[column];
			++_columnHits[column];
		}
	}
}

void PersistenceHistogram::OnSweepFinished()
{
	std::lock_guard lock(_mutex);
	if (_chunks.empty())
		return;

	++_chunks.back().sweeps;
	++_windowSweeps;
	DropExpiredChunksLocked();
	if (_chunks.back().sweeps >= ChunkSweepsLocked())
		_chunks.push_back(EmptyChunkLocked());

	auto now = std::chrono::steady_clock::now();
	if (_lastSweepTime != std::chrono::steady_clock::time_point{})
	{
		float seconds = std::chrono::duration<float>(now - _lastSweepTime).count();
		// A longer gap is a pause (run toggle, mode switch), not the sweep rate.
		if (seconds > 0.0f && seconds < kMaxSweepIntervalSeconds)
		{
			// The interval is averaged, not its inverse: one USB transfer can carry several short sweeps, which arrive
			// microseconds apart, and averaging 1/interval would let those near-zero gaps dominate.
			_meanSweepSeconds = _meanSweepSeconds == 0.0f
				? seconds
				: _meanSweepSeconds + kRateSmoothing * (seconds - _meanSweepSeconds);
		}
	}
	_lastSweepTime = now;
	++_generation;
}

float PersistenceHistogram::SweepsPerSecondLocked() const
{
	return _meanSweepSeconds > 0.0f ? 1.0f / _meanSweepSeconds : 0.0f;
}

void PersistenceHistogram::ResetLocked()
{
	_chunks.clear();
	std::fill(_counts.begin(), _counts.end(), 0);
	std::fill(_columnHits.begin(), _columnHits.end(), 0);
	_windowSweeps = 0;
	_lastSweepTime = {};
	_meanSweepSeconds = 0.0f;
	++_generation;
}

void PersistenceHistogram::Reset()
{
	std::lock_guard lock(_mutex);
	ResetLocked();
}

void PersistenceHistogram::SetHistory(int historySweeps)
{
	std::lock_guard lock(_mutex);
	historySweeps = std::max(1, historySweeps);
	if (historySweeps == _historySweeps)
		return;
	_historySweeps = historySweeps;
	DropExpiredChunksLocked();
	++_generation;
}

float PersistenceHistogram::SweepsPerSecond() const
{
	std::lock_guard lock(_mutex);
	return SweepsPerSecondLocked();
}

void PersistenceHistogram::CopySnapshot(PersistenceSnapshot& snapshot) const
{
	std::lock_guard lock(_mutex);
	if (snapshot.generation != _generation)
	{
		snapshot.counts = _counts;
		snapshot.columnHits = _columnHits;
	}
	snapshot.generation = _generation;
	snapshot.lowHz = _grid.lowHz;
	snapshot.binWidthHz = _grid.binWidthHz;
	snapshot.columns = _grid.columnCount;
	snapshot.sweepCount = _windowSweeps;
	snapshot.historySweeps = _historySweeps;
	snapshot.sweepsPerSecond = SweepsPerSecondLocked();
}

} // namespace rf
