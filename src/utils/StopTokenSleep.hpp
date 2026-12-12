// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace utils
{

// Sleeps for the given duration, but returns early once a stop is requested on the token, so a thread pausing in a
// loop never holds up its jthread's join.
inline void SleepUnlessStopped(std::stop_token stopToken, std::chrono::milliseconds duration)
{
	std::mutex mutex;
	std::condition_variable_any wake;
	std::unique_lock lock(mutex);
	// Nothing ever notifies: only the timeout or the stop token ends the wait
	wake.wait_for(lock, stopToken, duration,
		[]
		{
			return false;
		});
}

} // namespace utils
