// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "ISpectrumScanner.hpp"
#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

namespace rf
{

// A copy of the histogram for drawing
struct PersistenceSnapshot
{
	// Changes whenever the histogram does; 0 means "never filled"
	uint64_t generation{0};
	uint64_t lowHz{0};
	double binWidthHz{0.0};
	int columns{0};
	// Sweeps currently in the window, at most historySweeps
	int sweepCount{0};
	int historySweeps{0};
	float sweepsPerSecond{0.0f};
	// columns × PersistenceHistogram::kLevelCount, column-major: counts[column * kLevelCount + level]
	std::vector<uint16_t> counts;
};

// How often each bin reached each power level over the last historySweeps sweeps. Levels are 1 dB rows from
// kTopLevelDbfs down. The window is exact: each new sweep is added and the oldest one subtracted, so "the last 500
// sweeps" means exactly that.
//
// OnSweep runs on the scanner's streaming thread, CopySnapshot on the render thread; a mutex guards the state.
class PersistenceHistogram final : public ISweepSink
{
public:
	static constexpr int kLevelCount = 130;
	static constexpr float kTopLevelDbfs = 0.0f;

	explicit PersistenceHistogram(int historySweeps);

	void OnSweep(const Sweep& sweep) override;

	// Empties the window. The next sweep sets the bin layout.
	void Reset();

	// Changes the window length, dropping the oldest sweeps when it shrinks
	void SetHistory(int historySweeps);

	// Copies the state into snapshot. The counts are only copied when they changed since snapshot was taken.
	void CopySnapshot(PersistenceSnapshot& snapshot) const;

	// The measured sweep rate, without copying the counts; 0 until two sweeps arrived
	[[nodiscard]] float SweepsPerSecond() const;

private:
	// One sweep's level per bin, trace after trace; kNoLevel where a trace had no data
	using LevelRow = std::vector<uint8_t>;
	static constexpr uint8_t kNoLevel = 0xFF;

	[[nodiscard]] static uint8_t LevelOf(float powerDbfs);
	void AddRow(const LevelRow& row, int delta);
	void DropOldestUntil(size_t maxRows);
	void ResetLocked();
	[[nodiscard]] float SweepsPerSecondLocked() const;

	mutable std::mutex _mutex;
	uint64_t _generation{0};
	uint64_t _lowHz{0};
	double _binWidthHz{0.0};
	int _columns{0};
	int _historySweeps;
	std::deque<LevelRow> _window;
	std::vector<uint16_t> _counts;
	std::chrono::steady_clock::time_point _lastSweepTime;
	// Smoothed time between sweeps; 0 until two sweeps arrived
	float _meanSweepSeconds{0.0f};
};

} // namespace rf
