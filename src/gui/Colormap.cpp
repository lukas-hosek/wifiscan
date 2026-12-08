// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Colormap.hpp"
#include <algorithm>
#include <cmath>

namespace gui
{

namespace
{

// A gradient stop: position 0..1 and its colour
struct ColorStop
{
	float position;
	int red;
	int green;
	int blue;
};

// The stops from the design's Spectrum+RF plate
constexpr std::array<ColorStop, 6> kVioletStops{{
	{0.00f, 0x0e, 0x0f, 0x1f},
	{0.18f, 0x1e, 0x16, 0x50},
	{0.40f, 0x4c, 0x1d, 0x95},
	{0.60f, 0x7c, 0x3a, 0xed},
	{0.80f, 0xc0, 0x84, 0xfc},
	{1.00f, 0xfa, 0xe8, 0xff},
}};
constexpr std::array<ColorStop, 6> kMagmaStops{{
	{0.00f, 0x0c, 0x0b, 0x18},
	{0.20f, 0x3b, 0x0f, 0x70},
	{0.40f, 0x8c, 0x29, 0x81},
	{0.60f, 0xde, 0x49, 0x68},
	{0.80f, 0xfe, 0x9f, 0x6d},
	{1.00f, 0xfc, 0xfd, 0xbf},
}};
constexpr std::array<ColorStop, 2> kGreyStops{{
	{0.00f, 0x0e, 0x10, 0x16},
	{1.00f, 0xf2, 0xf4, 0xf8},
}};

std::array<ImU32, kColormapSteps> Quantise(std::span<const ColorStop> stops)
{
	std::array<ImU32, kColormapSteps> steps{};
	for (int step = 0; step < kColormapSteps; ++step)
	{
		float t = static_cast<float>(step) / static_cast<float>(kColormapSteps - 1);
		size_t segment = 0;
		while (segment + 2 < stops.size() && t > stops[segment + 1].position)
			++segment;
		const ColorStop& from = stops[segment];
		const ColorStop& to = stops[segment + 1];
		float u = std::clamp((t - from.position) / (to.position - from.position), 0.0f, 1.0f);
		auto mix = [u](int a, int b)
		{
			return static_cast<int>(std::lround(static_cast<float>(a) + static_cast<float>(b - a) * u));
		};
		steps[static_cast<size_t>(step)] =
			IM_COL32(mix(from.red, to.red), mix(from.green, to.green), mix(from.blue, to.blue), 255);
	}
	return steps;
}

} // namespace

std::span<const ImU32> ColormapSteps(Colormap map)
{
	// Built once on first use
	static const std::array<ImU32, kColormapSteps> kViolet = Quantise(kVioletStops);
	static const std::array<ImU32, kColormapSteps> kMagma = Quantise(kMagmaStops);
	static const std::array<ImU32, kColormapSteps> kGrey = Quantise(kGreyStops);
	switch (map)
	{
	case Colormap::Magma:
		return kMagma;
	case Colormap::Grey:
		return kGrey;
	case Colormap::Violet:
		break;
	}
	return kViolet;
}

} // namespace gui
