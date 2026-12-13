// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "RateMeter.hpp"
#include <sys/resource.h>

namespace utils
{

void RateMeter::Update(uint64_t counter, Clock::time_point now)
{
	// A counter that went back started over: begin a new window from it
	if (!_windowStartCounter || counter < *_windowStartCounter)
	{
		_windowStartCounter = counter;
		_windowStartTime = now;
		return;
	}
	Clock::duration elapsed = now - _windowStartTime;
	if (elapsed < _minWindow)
		return;
	_perSecond = static_cast<double>(counter - *_windowStartCounter) / std::chrono::duration<double>(elapsed).count();
	_windowStartCounter = counter;
	_windowStartTime = now;
}

void RateMeter::Reset()
{
	_windowStartCounter.reset();
	_perSecond.reset();
}

uint64_t ProcessCpuTimeNs()
{
	rusage usage{};
	getrusage(RUSAGE_SELF, &usage);
	auto toNs = [](const timeval& time)
	{
		return static_cast<uint64_t>(time.tv_sec) * 1'000'000'000u + static_cast<uint64_t>(time.tv_usec) * 1'000u;
	};
	return toNs(usage.ru_utime) + toNs(usage.ru_stime);
}

} // namespace utils
