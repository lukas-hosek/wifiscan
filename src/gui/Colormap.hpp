// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <array>
#include <imgui.h>
#include <span>

namespace gui
{

// Colour maps for measured RF density, low to high. Violet is the default: RF keeps to violet so it never borrows
// the green / lime / amber / red the APs use for signal strength.
enum class Colormap
{
	Violet,
	Magma,
	Grey,
};

// Same order as Colormap
inline constexpr std::array<const char*, 3> kColormapNames{"Violet", "Magma", "Grey"};

// The map quantised to kColormapSteps opaque colours, low to high
inline constexpr int kColormapSteps = 48;
[[nodiscard]] std::span<const ImU32> ColormapSteps(Colormap map);

} // namespace gui
