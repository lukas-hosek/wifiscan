// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace rf
{

// A Hann-windowed complex FFT of a fixed length over 8-bit I/Q samples, reporting power per FFT bin. The plan is
// built once, so a sweep can run thousands of transforms a second without allocating.
class WindowedFft
{
public:
	explicit WindowedFft(size_t size);
	~WindowedFft();

	WindowedFft(const WindowedFft&) = delete;
	WindowedFft& operator=(const WindowedFft&) = delete;

	[[nodiscard]] size_t Size() const noexcept { return _window.size(); }

	// interleavedIq holds Size() I/Q pairs. Writes Size() linear power values in FFT order (bin 0 = DC, the upper
	// half = negative frequencies), scaled so a full-scale signal concentrated in one bin is 1.0 before windowing
	// loss, matching hackrf_sweep's dBFS.
	void ComputePower(std::span<const int8_t> interleavedIq, std::span<float> powerOut);

private:
	struct Plan;

	std::vector<float> _window;
	std::unique_ptr<Plan> _plan;
};

} // namespace rf
