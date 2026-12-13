// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Theme.hpp"
#include <imgui_bevel/Style.hpp>
#include <imgui_bevel/ThemeRegistry.hpp>
#include <imgui_bevel/Themes.hpp>

namespace gui::theme
{

namespace
{

// The colours a bevel palette doesn't hold, for one kind of background
struct BackgroundColors
{
	ImU32 gridLine;
	ImU32 shortcutHint;
	ImU32 connectedNetwork;
	ImU32 warning;
	ImU32 signalStrong;
	ImU32 signalGood;
	ImU32 signalMedium;
	ImU32 signalWeak;
	// signalWeak lightened (on a dark background) so small text stays readable
	ImU32 signalWeakText;
	ImU32 rfAccent;
};

constexpr BackgroundColors kDarkColors{
	.gridLine = IM_COL32(60, 60, 60, 200),
	.shortcutHint = IM_COL32(100, 88, 60, 255),
	.connectedNetwork = IM_COL32(74, 222, 128, 255),
	.warning = IM_COL32(245, 158, 11, 255),
	.signalStrong = IM_COL32(52, 211, 96, 255),
	.signalGood = IM_COL32(163, 230, 53, 255),
	.signalMedium = IM_COL32(245, 158, 11, 255),
	.signalWeak = IM_COL32(220, 68, 50, 255),
	.signalWeakText = IM_COL32(242, 107, 87, 255),
	.rfAccent = IM_COL32(167, 139, 250, 255),
};

// The same hues, dark enough for text to keep 4.5:1 on the light backgrounds
constexpr BackgroundColors kLightColors{
	.gridLine = IM_COL32(0, 0, 0, 40),
	.shortcutHint = IM_COL32(125, 112, 84, 255),
	.connectedNetwork = IM_COL32(21, 128, 61, 255),
	.warning = IM_COL32(180, 83, 9, 255),
	.signalStrong = IM_COL32(22, 101, 52, 255),
	.signalGood = IM_COL32(63, 98, 18, 255),
	.signalMedium = IM_COL32(146, 64, 14, 255),
	.signalWeak = IM_COL32(185, 28, 28, 255),
	.signalWeakText = IM_COL32(185, 28, 28, 255),
	.rfAccent = IM_COL32(109, 40, 217, 255),
};

// Alphas of the translucent tints laid over the background
constexpr float kSurfaceAltAlpha = 5.0f / 255.0f;
constexpr float kSlotDividerAlpha = 13.0f / 255.0f;
constexpr float kEmptySlotAlpha = 8.0f / 255.0f;
constexpr float kRfLimitHatchAlpha = 11.0f / 255.0f;
constexpr float kRfLimitEdgeAlpha = 115.0f / 255.0f;

size_t gCurrentIndex = 0;
// Set by ScopedDarkColors
bool gForcedDark = false;

void ApplyImGuiOverrides()
{
	ImVec4* colors = ImGui::GetStyle().Colors;
	auto set = [colors](ImGuiCol slot, UiColor color)
	{
		colors[slot] = ImGui::ColorConvertU32ToFloat4(Color(color));
	};
	set(ImGuiCol_TableHeaderBg, UiColor::AppBackground);
	set(ImGuiCol_TableRowBg, UiColor::RowBg);
	set(ImGuiCol_TableRowBgAlt, UiColor::SurfaceAlt);
	set(ImGuiCol_TableBorderLight, UiColor::Border);
	set(ImGuiCol_TableBorderStrong, UiColor::BorderStrong);
	set(ImGuiCol_Separator, UiColor::Border);
	set(ImGuiCol_ScrollbarGrab, UiColor::ScrollbarGrab);
	set(ImGuiCol_ScrollbarGrabHovered, UiColor::ScrollbarGrabHover);
	set(ImGuiCol_ScrollbarGrabActive, UiColor::ScrollbarGrabHover);
	set(ImGuiCol_Header, UiColor::SelectionBg);
	set(ImGuiCol_HeaderHovered, UiColor::SelectionBgHover);
	set(ImGuiCol_HeaderActive, UiColor::SelectionBgActive);
}

} // namespace

void Apply(size_t themeIndex)
{
	std::span<const bevel::Theme> themes = bevel::Themes();
	if (themeIndex >= themes.size())
		return;
	gCurrentIndex = themeIndex;
	bevel::ApplyTheme(themes[themeIndex]);
	ApplyImGuiOverrides();
}

size_t CurrentIndex() { return gCurrentIndex; }

ImU32 Color(UiColor element)
{
	// Forced dark only ever under a light theme: then the dark default, Navy, stands in
	const bevel::Palette& palette = gForcedDark ? bevel::themes::Navy : bevel::GetStyle().colors;
	bool isLight = bevel::GetStyle().isLight && !gForcedDark;
	const BackgroundColors& background = isLight ? kLightColors : kDarkColors;

	switch (element)
	{
	case UiColor::AppBackground:
		return palette.background;
	case UiColor::Accent:
		return palette.accent;
	case UiColor::PrimaryText:
		return palette.text;
	case UiColor::DataValue:
		return palette.valueText;
	case UiColor::StatusText:
	case UiColor::Muted:
		return palette.mutedText;
	case UiColor::ShortcutHint:
		return background.shortcutHint;
	case UiColor::ConnectedNetwork:
		return background.connectedNetwork;
	case UiColor::Warning:
		return background.warning;
	case UiColor::SignalStrong:
		return background.signalStrong;
	case UiColor::SignalGood:
		return background.signalGood;
	case UiColor::SignalMedium:
		return background.signalMedium;
	case UiColor::SignalWeak:
		return background.signalWeak;
	case UiColor::SignalWeakText:
		return background.signalWeakText;
	case UiColor::Surface:
		return palette.keyFace;
	case UiColor::RowBg:
		return IM_COL32(0, 0, 0, 0);
	case UiColor::SurfaceAlt:
		return WithAlpha(palette.listHoverTint, kSurfaceAltAlpha);
	// A light theme's etch highlight is near white, so its lines take the key shadow, as bevel's own borders do
	case UiColor::Border:
		return isLight ? palette.keyShadow : palette.etchHighlight;
	case UiColor::BorderStrong:
		return isLight ? palette.keyShadow : palette.wellHighlight;
	case UiColor::SelectionBg:
		return WithAlpha(palette.accent, bevel::kListSelectedAlpha);
	case UiColor::SelectionBgHover:
		return WithAlpha(palette.listHoverTint, bevel::kListHoveredAlpha);
	case UiColor::SelectionBgActive:
		return WithAlpha(palette.accent, bevel::kListActiveAlpha);
	case UiColor::MeterTrack:
		return palette.keyFaceHeld;
	case UiColor::GridLine:
		return background.gridLine;
	case UiColor::SlotDivider:
		return WithAlpha(palette.listHoverTint, kSlotDividerAlpha);
	case UiColor::EmptySlot:
		return WithAlpha(palette.listHoverTint, kEmptySlotAlpha);
	case UiColor::RfAccent:
		return background.rfAccent;
	case UiColor::RfLimitHatch:
		return WithAlpha(palette.listHoverTint, kRfLimitHatchAlpha);
	case UiColor::RfLimitEdge:
		return WithAlpha(palette.mutedText, kRfLimitEdgeAlpha);
	// Like bevel's own scrollbar grabs: a light theme's highlights are near white
	case UiColor::ScrollbarGrab:
		return isLight ? palette.keyShadow : palette.popoverHighlight;
	case UiColor::ScrollbarGrabHover:
		return isLight ? palette.wellShadow : palette.keyHighlight;
	case UiColor::SlotCountText:
		return isLight ? palette.text : IM_COL32_WHITE;
	}
	return IM_COL32_WHITE;
}

ImU32 SignalColor(int signalDbm)
{
	if (signalDbm >= -60)
		return Color(UiColor::SignalStrong);
	if (signalDbm >= -70)
		return Color(UiColor::SignalGood);
	if (signalDbm >= -80)
		return Color(UiColor::SignalMedium);
	return Color(UiColor::SignalWeak);
}

ImU32 SignalTextColor(int signalDbm)
{
	if (signalDbm < -80)
		return Color(UiColor::SignalWeakText);
	return SignalColor(signalDbm);
}

ImU32 WithAlpha(ImU32 color, float alphaScale) { return bevel::WithAlpha(color, alphaScale); }

ScopedDarkColors::ScopedDarkColors() : _active(bevel::GetStyle().isLight), _wasForced(gForcedDark)
{
	if (_active)
		gForcedDark = true;
}

ScopedDarkColors::~ScopedDarkColors() { gForcedDark = _wasForced; }

} // namespace gui::theme
