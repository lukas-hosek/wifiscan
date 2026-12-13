// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <imgui.h>
#include <imgui_bevel/Style.hpp>

namespace gui
{

// Helpers shared across the GUI panels. The interactive controls (keys, sliders, combo boxes, popovers) come from
// imgui-bevel (third_party/imgui-bevel).

// The desktop content scale (style.FontScaleDpi, never 0). Multiply the design's 1x px constants by it.
using bevel::DpiScale;

// Draws a small rounded label with its top-left corner at topLeft, its text at fontSize (unscaled px). Draw-list
// only: it is not an ImGui item and doesn't move the cursor. Pass a transparent fill or border to leave that part out.
void DrawPill(
	ImDrawList* draw, ImVec2 topLeft, const char* text, float fontSize, ImU32 fill, ImU32 border, ImU32 textColor);

// Size DrawPill takes for this text at fontSize
[[nodiscard]] ImVec2 PillSize(const char* text, float fontSize);

} // namespace gui
