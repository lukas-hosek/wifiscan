// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <chrono>
#include <cstdint>
#include <optional>

namespace utils
{

// The rate of a cumulative counter per second, averaged over windows of at least minWindow so it reads steadily
// when fed every frame. Fed CPU time in nanoseconds, the rate / 1e7 is the load in % of one core.
class RateMeter
{
public:
	using Clock = std::chrono::steady_clock;

	explicit RateMeter(Clock::duration minWindow = std::chrono::seconds(1)) : _minWindow(minWindow) {}

	// Takes the counter's current value; the rate updates once a window has passed
	void Update(uint64_t counter, Clock::time_point now = Clock::now());

	// Units per second over the last whole window; nullopt until the first one ends
	[[nodiscard]] std::optional<double> PerSecond() const noexcept { return _perSecond; }

	// Forgets the rate, for a counter that starts over
	void Reset();

private:
	Clock::duration _minWindow;
	std::optional<uint64_t> _windowStartCounter;
	Clock::time_point _windowStartTime;
	std::optional<double> _perSecond;
};

// CPU time the whole process has used so far, user and system, all threads
[[nodiscard]] uint64_t ProcessCpuTimeNs();

// A CPU-time rate in ns/s as a load in % of one core, as top shows it
[[nodiscard]] constexpr double CpuLoadPercent(double cpuNsPerSecond) { return cpuNsPerSecond / 1e7; }

} // namespace utils
