// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <cstdint>
#include <imgui.h>
#include <span>

namespace gui
{

// Custom ImGui widgets shared across the GUI panels.

// The desktop content scale (style.FontScaleDpi, never 0). Multiply the design's 1x px constants by it.
[[nodiscard]] float DpiScale();

// A horizontal segmented "pill" toggle: a single rounded-bordered container split into
// N segments. The selected segment is filled with the Accent color; the rest render as
// muted text. The caller owns the selection state (single source of truth); selectedIndex
// is read and updated in place. Returns true if the user changed the selection this frame.
// id must be unique within the window. Bit i of disabledMask greys out segment i: it can't be
// hovered or clicked.
bool SegmentedControl(
	const char* id, std::span<const char* const> labels, int& selectedIndex, uint32_t disabledMask = 0);

// Width SegmentedControl will take for these labels, so a caller can right-align it.
[[nodiscard]] float SegmentedControlWidth(std::span<const char* const> labels);

// Height of a SegmentedControl in the current font, so other toolbar controls can match it
[[nodiscard]] float SegmentedControlHeight();

// Draws a small rounded label with its top-left corner at topLeft, its text at fontSize (unscaled px). Draw-list
// only: it is not an ImGui item and doesn't move the cursor. Pass a transparent fill or border to leave that part out.
void DrawPill(
	ImDrawList* draw, ImVec2 topLeft, const char* text, float fontSize, ImU32 fill, ImU32 border, ImU32 textColor);

// Size DrawPill takes for this text at fontSize
[[nodiscard]] ImVec2 PillSize(const char* text, float fontSize);

} // namespace gui
