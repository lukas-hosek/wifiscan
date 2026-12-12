// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "ISpectrumScanner.hpp"
#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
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
	// Sweeps currently in the window: at least historySweeps once it is full, at most one chunk more
	int sweepCount{0};
	int historySweeps{0};
	float sweepsPerSecond{0.0f};
	// columns × PersistenceHistogram::kLevelCount, column-major: counts[column * kLevelCount + level]
	std::vector<uint32_t> counts;
	// Per column, the hits over all levels. Columns differ: the middle of each step is covered by both of its tunings.
	std::vector<uint32_t> columnHits;
};

// How often each bin reached each power level over the last historySweeps sweeps. Levels are 1 dB rows from
// kTopLevelDbfs down. Every FFT of every tuning is one hit, so a level's share of a column's hits is the share of
// time the spectrum sat at that level.
//
// Keeping every FFT to subtract it later would take gigabytes, so the window is kept in kChunkCount chunks of
// consecutive sweeps: once the newer chunks hold historySweeps sweeps, the oldest one is subtracted as a whole. The
// window therefore spans the last historySweeps sweeps plus less than one chunk.
//
// The sink calls run on the scanner's streaming thread, CopySnapshot on the render thread; a mutex guards the state.
class PersistenceHistogram final : public ISweepSink
{
public:
	static constexpr int kLevelCount = 130;
	static constexpr float kTopLevelDbfs = 0.0f;

	explicit PersistenceHistogram(int historySweeps);

	void OnSweepStarted(const SweepGrid& grid) override;
	void OnTuning(const TuningCapture& capture) override;
	void OnSweepFinished() override;

	// Empties the window. The next sweep sets the bin layout.
	void Reset();

	// Changes the window length, dropping the oldest sweeps when it shrinks
	void SetHistory(int historySweeps);

	// Copies the state into snapshot. The counts are only copied when they changed since snapshot was taken.
	void CopySnapshot(PersistenceSnapshot& snapshot) const;

	// The measured sweep rate, without copying the counts; 0 until two sweeps arrived
	[[nodiscard]] float SweepsPerSecond() const;

private:
	// The window is split into this many chunks; more would follow the history more closely but cost memory
	static constexpr int kChunkCount = 10;

	// The hits of consecutive sweeps, laid out like the totals
	struct Chunk
	{
		std::vector<uint32_t> counts;
		std::vector<uint32_t> columnHits;
		int sweeps{0};
	};

	[[nodiscard]] static int LevelOf(float powerDbfs);
	[[nodiscard]] int ChunkSweepsLocked() const;
	// A chunk of the current layout with no hits, reusing a dropped chunk's memory when there is one
	[[nodiscard]] Chunk EmptyChunkLocked();
	// Subtracts the oldest chunks while the newer ones still hold the whole history
	void DropExpiredChunksLocked();
	void ResetLocked();
	[[nodiscard]] float SweepsPerSecondLocked() const;

	mutable std::mutex _mutex;
	uint64_t _generation{0};
	SweepGrid _grid;
	int _historySweeps;
	// Oldest first; the last one is being filled
	std::deque<Chunk> _chunks;
	// A dropped chunk, kept so a full window doesn't allocate a new one every chunk
	std::optional<Chunk> _spareChunk;
	// Sums over all chunks
	std::vector<uint32_t> _counts;
	std::vector<uint32_t> _columnHits;
	int _windowSweeps{0};
	std::chrono::steady_clock::time_point _lastSweepTime;
	// Smoothed time between sweeps; 0 until two sweeps arrived
	float _meanSweepSeconds{0.0f};
};

} // namespace rf
