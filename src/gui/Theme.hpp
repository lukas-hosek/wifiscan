// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <imgui.h>

namespace gui::theme
{

// The GUI's dark-navy palette. It started as RGB equivalents of tui::theme::UiColor (src/tui/Theme.hpp) and has
// since been tuned for the GUI, so the two are no longer kept identical.
enum class UiColor
{
	AppBackground,
	// Interactive highlights: active band and mode, primary channel labels, selection
	Accent,
	// Text, strongest to weakest
	PrimaryText,
	DataValue,
	StatusText,
	Muted,
	ShortcutHint,
	ConnectedNetwork,
	// Warning text, e.g. an Open network
	Warning,
	// Signal strokes and fills
	SignalStrong,
	SignalGood,
	SignalMedium,
	SignalWeak,
	// SignalWeak lightened so small text stays readable on the dark background
	SignalWeakText,
	// ImGui chrome: surfaces, borders, and selection states
	Surface,
	// Transparent base table row (inherits window bg) and 2% white alt stripe
	RowBg,
	SurfaceAlt,
	Border,
	BorderStrong,
	SelectionBg,
	SelectionBgHover,
	SelectionBgActive,
	// Charts and meters
	MeterTrack,
	GridLine,
	SlotDivider,
	EmptySlot,
	// Measured RF (Spectrum+RF): its own hue, so it never reads as an AP's signal-strength colour
	RfAccent,
	// The part of a band above the SDR's rated range: faint hatch lines and the edge where it starts
	RfLimitHatch,
	RfLimitEdge,
	// Popover windows such as the HackRF settings
	PopoverBg,
	// Bevelled controls, lit from the top left. A well (trough, slider, combo, checkbox) is sunk into the surface: its
	// shadow edge is top/left, its highlight bottom/right.
	WellFill,
	WellShadow,
	WellHighlight,
	// A key (segment, icon toggle, push button) is raised: highlight top/left, shadow bottom/right. Held or latched on,
	// it sinks into the well and its edges swap.
	KeyFace,
	KeyFaceHover,
	KeyFaceHeld,
	KeyFaceOn,
	KeyFaceOnHover,
	KeyHighlight,
	KeyHighlightHover,
	KeyShadow,
	// The bottom/right edge of a key latched on
	KeyOnHighlight,
	// The darkest line: a standalone key's ring, a held key's top/left, frame borders and the dark half of a rule
	Outline,
	// Labels of keys latched on, and check marks
	AccentText,
	AccentTextHover,
	// The slider grab's bottom/right edge; its top/left is AccentTextHover
	GrabShadow,
	SliderTick,
	// The popover's inner top/left edge
	PopoverHighlight,
	ScrollbarGrab,
	ScrollbarGrabHover,
};

[[nodiscard]] ImU32 Color(UiColor element);

// Returns a color scaled by signal strength, using the same thresholds as tui::theme::SignalColor: >= -60 dBm
// strong, >= -70 good, >= -80 medium, else weak.
[[nodiscard]] ImU32 SignalColor(int signalDbm);

// SignalColor for text: identical except that weak uses the lighter SignalWeakText.
[[nodiscard]] ImU32 SignalTextColor(int signalDbm);

// The color with its alpha multiplied by alphaScale (0..1)
[[nodiscard]] ImU32 WithAlpha(ImU32 color, float alphaScale);

} // namespace gui::theme
