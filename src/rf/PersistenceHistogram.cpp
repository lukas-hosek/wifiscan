// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "PersistenceHistogram.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>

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

uint8_t PersistenceHistogram::LevelOf(float powerDbfs)
{
	if (std::isnan(powerDbfs))
		return kNoLevel;
	// Level 0 is the 1 dB just below the top; anything stronger or weaker lands in the first or last row.
	float level = std::floor(kTopLevelDbfs - powerDbfs);
	return static_cast<uint8_t>(std::clamp(level, 0.0f, static_cast<float>(kLevelCount - 1)));
}

void PersistenceHistogram::AddRow(const LevelRow& row, int delta)
{
	for (size_t i = 0; i < row.size(); ++i)
	{
		if (row[i] == kNoLevel)
			continue;
		// The row holds the sweep's traces back to back
		size_t column = i % static_cast<size_t>(_columns);
		uint16_t& count = _counts[column * kLevelCount + row[i]];
		count = static_cast<uint16_t>(count + delta);
	}
}

void PersistenceHistogram::DropOldestUntil(size_t maxRows)
{
	while (_window.size() > maxRows)
	{
		AddRow(_window.front(), -1);
		_window.pop_front();
	}
}

void PersistenceHistogram::OnSweep(const Sweep& sweep)
{
	std::lock_guard lock(_mutex);

	// A different bin layout means the sweep was reconfigured; the old counts no longer line up with its bins.
	auto columns = static_cast<int>(sweep.tracesDbfs.front().size());
	if (columns != _columns || sweep.lowHz != _lowHz || sweep.binWidthHz != _binWidthHz)
	{
		ResetLocked();
		_columns = columns;
		_lowHz = sweep.lowHz;
		_binWidthHz = sweep.binWidthHz;
		_counts.assign(static_cast<size_t>(columns) * kLevelCount, 0);
	}

	LevelRow row;
	row.reserve(sweep.tracesDbfs.size() * static_cast<size_t>(columns));
	for (const std::vector<float>& trace : sweep.tracesDbfs)
		std::transform(trace.begin(), trace.end(), std::back_inserter(row), LevelOf);
	DropOldestUntil(static_cast<size_t>(_historySweeps - 1));
	AddRow(row, +1);
	_window.push_back(std::move(row));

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
	_window.clear();
	std::fill(_counts.begin(), _counts.end(), 0);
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
	DropOldestUntil(static_cast<size_t>(_historySweeps));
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
		snapshot.counts = _counts;
	snapshot.generation = _generation;
	snapshot.lowHz = _lowHz;
	snapshot.binWidthHz = _binWidthHz;
	snapshot.columns = _columns;
	snapshot.sweepCount = static_cast<int>(_window.size());
	snapshot.historySweeps = _historySweeps;
	snapshot.sweepsPerSecond = SweepsPerSecondLocked();
}

} // namespace rf
