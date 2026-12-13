// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <cstddef>
#include <imgui.h>

namespace gui::theme
{

// The GUI's colours by role. They follow the current imgui-bevel theme (bevel::Themes(), picked in the status bar):
// the neutrals come from its palette, the rest (signal, warning and RF colours) from a set for dark backgrounds or one
// for light ones, as the theme's isLight says. The dark set started as RGB equivalents of tui::theme::UiColor
// (src/tui/Theme.hpp) and has since been tuned for the GUI, so the two are no longer kept identical.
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
	// ImGui's scrollbar grab
	ScrollbarGrab,
	ScrollbarGrabHover,
	// An AP count on a lit lane slot
	SlotCountText,
};

// Switches the GUI to theme themeIndex of bevel::Themes(): the bevelled controls, ImGui's own colours and Color()
void Apply(size_t themeIndex);

[[nodiscard]] size_t CurrentIndex();

[[nodiscard]] ImU32 Color(UiColor element);

// Returns a color scaled by signal strength, using the same thresholds as tui::theme::SignalColor: >= -60 dBm
// strong, >= -70 good, >= -80 medium, else weak.
[[nodiscard]] ImU32 SignalColor(int signalDbm);

// SignalColor for text: identical except that weak uses the lighter SignalWeakText.
[[nodiscard]] ImU32 SignalTextColor(int signalDbm);

// The color with its alpha multiplied by alphaScale (0..1)
[[nodiscard]] ImU32 WithAlpha(ImU32 color, float alphaScale);

// While it lives, Color() gives the dark Navy colours even when the current theme is light, for a plot that stays
// dark in every theme (the RF heat map, whose colormaps show density as brightness against black). The bevelled
// controls are not affected. Active() says whether it changed anything: only under a light theme.
class ScopedDarkColors
{
public:
	ScopedDarkColors();
	~ScopedDarkColors();
	ScopedDarkColors(const ScopedDarkColors&) = delete;
	ScopedDarkColors& operator=(const ScopedDarkColors&) = delete;

	[[nodiscard]] bool Active() const noexcept { return _active; }

private:
	bool _active;
	bool _wasForced;
};

} // namespace gui::theme
