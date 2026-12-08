// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Fft.hpp"
#include <cassert>
#include <cmath>
#include <numbers>

// One transform per sweep block is far too small to be worth PocketFFT's thread pool.
#define POCKETFFT_NO_MULTITHREADING
#include <pocketfft_hdronly.h>

namespace rf
{

// PocketFFT's reusable 1-D plan lives in its detail namespace; the public c2c() would rebuild a plan per call.
struct WindowedFft::Plan
{
	explicit Plan(size_t size) : transform(size), buffer(size) {}

	pocketfft::detail::pocketfft_c<float> transform;
	std::vector<pocketfft::detail::cmplx<float>> buffer;
};

WindowedFft::WindowedFft(size_t size) : _window(size), _plan(std::make_unique<Plan>(size))
{
	// Hann, the same as hackrf_sweep, so readings are comparable with its output
	for (size_t i = 0; i < size; ++i)
		_window[i] = static_cast<float>(
			0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(size - 1))));
}

WindowedFft::~WindowedFft() = default;

void WindowedFft::ComputePower(std::span<const int8_t> interleavedIq, std::span<float> powerOut)
{
	size_t size = Size();
	assert(interleavedIq.size() >= 2 * size && powerOut.size() >= size);

	auto& buffer = _plan->buffer;
	for (size_t i = 0; i < size; ++i)
	{
		// int8 full scale is 128
		float re = static_cast<float>(interleavedIq[2 * i]) / 128.0f;
		float im = static_cast<float>(interleavedIq[2 * i + 1]) / 128.0f;
		buffer[i].Set(re * _window[i], im * _window[i]);
	}

	// The 1/N factor makes a full-scale tone read 0 dBFS (before the window's loss)
	_plan->transform.exec(buffer.data(), 1.0f / static_cast<float>(size), true);

	for (size_t i = 0; i < size; ++i)
		powerOut[i] = buffer[i].r * buffer[i].r + buffer[i].i * buffer[i].i;
}

} // namespace rf
