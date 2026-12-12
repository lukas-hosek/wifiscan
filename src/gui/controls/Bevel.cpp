// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Bevel.hpp"
#include "gui/ImGuiExtras.hpp"
#include "gui/Theme.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace gui::controls
{

namespace
{

using theme::UiColor;

constexpr float kPi = std::numbers::pi_v<float>;

// Height of the wells and push buttons in a form, in px at 1x scale
constexpr float kFieldHeight = 22.0f;

// A key latched on has a second, softer shadow line inside its dark top/left edge, so it reads as deeper than held
constexpr float kOnInnerShadowAlpha = 0.35f;

// The popover's drop shadow (CSS: 0 14px 36px, black at 60 %), faked with stacked translucent layers since ImGui
// draws no blurred shadows
constexpr float kShadowOffsetY = 14.0f;
constexpr float kShadowBlur = 36.0f;
constexpr float kShadowAlpha = 0.6f;
constexpr int kShadowLayers = 8;

} // namespace

float Bevel::KeyRadius() { return kCornerRadius * DpiScale(); }

float Bevel::FrameRadius() { return (kCornerRadius + 1.0f) * DpiScale(); }

float Bevel::GrabRadius() { return std::max(1.0f, kCornerRadius - 1.0f) * DpiScale(); }

float Bevel::EdgeWidth() { return std::max(1.0f, std::round(DpiScale())); }

float Bevel::FieldHeight() { return std::round(kFieldHeight * DpiScale()); }

float Bevel::RuleHeight() { return 2.0f * EdgeWidth(); }

KeyLook Bevel::LookOf(bool on, bool hovered, bool held, bool disabled)
{
	if (disabled)
		return KeyLook::Disabled;
	if (on)
		return hovered ? KeyLook::OnHovered : KeyLook::On;
	if (held)
		return KeyLook::Held;
	return hovered ? KeyLook::Hovered : KeyLook::Idle;
}

ImU32 Bevel::KeyTextColor(KeyLook look)
{
	switch (look)
	{
	case KeyLook::Hovered:
		return theme::Color(UiColor::PrimaryText);
	case KeyLook::On:
		return theme::Color(UiColor::AccentText);
	case KeyLook::OnHovered:
		return theme::Color(UiColor::AccentTextHover);
	case KeyLook::Disabled:
		return theme::WithAlpha(theme::Color(UiColor::Muted), 0.35f);
	case KeyLook::Idle:
	case KeyLook::Held:
		break;
	}
	return theme::Color(UiColor::Muted);
}

ImVec2 Bevel::ContentOffset(KeyLook look)
{
	bool sunk = look == KeyLook::Held || look == KeyLook::On || look == KeyLook::OnHovered;
	float edge = EdgeWidth();
	return sunk ? ImVec2(edge, edge) : ImVec2(0.0f, 0.0f);
}

void Bevel::DrawKey(ImDrawList* draw, const ImRect& rect, KeyLook look, bool standalone)
{
	ImRect key = Snapped(rect);
	float rounding = KeyRadius();
	float edge = EdgeWidth();

	switch (look)
	{
	case KeyLook::Idle:
	case KeyLook::Disabled:
		DrawBevelRect(draw, key, theme::Color(UiColor::KeyFace), theme::Color(UiColor::KeyHighlight),
			theme::Color(UiColor::KeyShadow), rounding);
		break;
	case KeyLook::Hovered:
		DrawBevelRect(draw, key, theme::Color(UiColor::KeyFaceHover), theme::Color(UiColor::KeyHighlightHover),
			theme::Color(UiColor::KeyShadow), rounding);
		break;
	case KeyLook::Held:
		DrawBevelRect(draw, key, theme::Color(UiColor::KeyFaceHeld), theme::Color(UiColor::Outline),
			theme::Color(UiColor::WellHighlight), rounding);
		break;
	case KeyLook::On:
	case KeyLook::OnHovered:
	{
		UiColor face = look == KeyLook::On ? UiColor::KeyFaceOn : UiColor::KeyFaceOnHover;
		DrawBevelRect(draw, key, theme::Color(face), theme::Color(UiColor::WellShadow),
			theme::Color(UiColor::KeyOnHighlight), rounding);
		StrokeHalf(draw, Expanded(key, -edge), Half::TopLeft, theme::WithAlpha(IM_COL32_BLACK, kOnInnerShadowAlpha),
			std::max(0.0f, rounding - edge));
		break;
	}
	}

	if (standalone)
		StrokeOutline(draw, Expanded(key, edge), theme::Color(UiColor::Outline), rounding + edge);
}

void Bevel::DrawWell(ImDrawList* draw, const ImRect& rect, WellKind kind)
{
	float rounding = kind == WellKind::Trough ? FrameRadius() : KeyRadius();
	DrawBevelRect(draw, Snapped(rect), theme::Color(UiColor::WellFill), theme::Color(UiColor::WellShadow),
		theme::Color(UiColor::WellHighlight), rounding);
}

void Bevel::DrawGrab(ImDrawList* draw, const ImRect& rect)
{
	DrawBevelRect(draw, Snapped(rect), theme::Color(UiColor::Accent), theme::Color(UiColor::AccentTextHover),
		theme::Color(UiColor::GrabShadow), GrabRadius());
}

void Bevel::DrawRaised(ImDrawList* draw, const ImRect& rect)
{
	ImRect frame = Snapped(rect);
	float rounding = FrameRadius();
	float edge = EdgeWidth();
	float innerRounding = std::max(0.0f, rounding - edge);

	// A popup window clips its draw list to its content; the frame's edges and the shadow lie outside that
	draw->PushClipRectFullScreen();
	DrawDropShadow(draw, frame, rounding);
	draw->AddRectFilled(frame.Min, frame.Max, theme::Color(UiColor::PopoverBg), rounding);
	StrokeOutline(draw, frame, theme::Color(UiColor::Outline), rounding);
	ImRect inner = Expanded(frame, -edge);
	StrokeHalf(draw, inner, Half::TopLeft, theme::Color(UiColor::PopoverHighlight), innerRounding);
	StrokeHalf(draw, inner, Half::BottomRight, theme::Color(UiColor::AppBackground), innerRounding);
	draw->PopClipRect();
}

void Bevel::DrawEtchedFrame(ImDrawList* draw, const ImRect& rect)
{
	ImRect frame = Snapped(rect);
	float rounding = FrameRadius();
	float edge = EdgeWidth();
	ImU32 light = theme::Color(UiColor::Border);

	StrokeOutline(draw, frame, theme::Color(UiColor::Outline), rounding);
	StrokeHalf(draw, Expanded(frame, -edge), Half::TopLeft, light, std::max(0.0f, rounding - edge));
	// The light line outside the bottom/right edge: the frame's outline shifted one edge down and right
	ImRect shifted(frame.Min + ImVec2(edge, edge), frame.Max + ImVec2(edge, edge));
	StrokeHalf(draw, shifted, Half::BottomRight, light, rounding);
}

void Bevel::DrawEtchedRule(ImDrawList* draw, float left, float right, float y)
{
	float edge = EdgeWidth();
	float top = std::round(y);
	draw->AddRectFilled(ImVec2(left, top), ImVec2(right, top + edge), theme::Color(UiColor::Outline));
	draw->AddRectFilled(
		ImVec2(left, top + edge), ImVec2(right, top + 2.0f * edge), theme::Color(UiColor::WellHighlight));
}

void Bevel::DrawBevelRect(ImDrawList* draw, const ImRect& rect, ImU32 fill, ImU32 light, ImU32 dark, float rounding)
{
	draw->AddRectFilled(rect.Min, rect.Max, fill, rounding);
	StrokeHalf(draw, rect, Half::TopLeft, light, rounding);
	StrokeHalf(draw, rect, Half::BottomRight, dark, rounding);
}

void Bevel::StrokeHalf(ImDrawList* draw, const ImRect& rect, Half half, ImU32 color, float rounding)
{
	// The stroke's centre line runs half an edge inside rect, so the edge covers whole pixels
	float edge = EdgeWidth();
	float inset = edge * 0.5f;
	float left = rect.Min.x + inset;
	float top = rect.Min.y + inset;
	float right = rect.Max.x - inset;
	float bottom = rect.Max.y - inset;
	float radius = std::max(0.0f, rounding - inset);

	ImVec2 topLeft(left + radius, top + radius);
	ImVec2 topRight(right - radius, top + radius);
	ImVec2 bottomRight(right - radius, bottom - radius);
	ImVec2 bottomLeft(left + radius, bottom - radius);

	// Angles run clockwise from +x on screen (y points down). The halves meet half-way round the top-right and
	// bottom-left corners.
	if (half == Half::TopLeft)
	{
		draw->PathArcTo(bottomLeft, radius, 0.75f * kPi, kPi);
		draw->PathArcTo(topLeft, radius, kPi, 1.5f * kPi);
		draw->PathArcTo(topRight, radius, 1.5f * kPi, 1.75f * kPi);
	}
	else
	{
		draw->PathArcTo(topRight, radius, 1.75f * kPi, 2.0f * kPi);
		draw->PathArcTo(bottomRight, radius, 0.0f, 0.5f * kPi);
		draw->PathArcTo(bottomLeft, radius, 0.5f * kPi, 0.75f * kPi);
	}
	draw->PathStroke(color, ImDrawFlags_None, edge);
}

void Bevel::StrokeOutline(ImDrawList* draw, const ImRect& rect, ImU32 color, float rounding)
{
	float edge = EdgeWidth();
	float inset = edge * 0.5f;
	draw->PathRect(rect.Min + ImVec2(inset, inset), rect.Max - ImVec2(inset, inset), std::max(0.0f, rounding - inset));
	draw->PathStroke(color, ImDrawFlags_Closed, edge);
}

void Bevel::DrawDropShadow(ImDrawList* draw, const ImRect& rect, float rounding)
{
	float scale = DpiScale();
	float blur = kShadowBlur * scale;
	ImVec2 offset(0.0f, kShadowOffsetY * scale);
	ImU32 layerColor = theme::WithAlpha(IM_COL32_BLACK, kShadowAlpha / kShadowLayers);
	// Layers from half the blur inside the shadow's box to half the blur outside it: they pile up to the full alpha
	// in the middle and fade out over the blur, like a Gaussian edge
	for (int layer = 0; layer < kShadowLayers; ++layer)
	{
		float spread = blur * ((static_cast<float>(layer) + 0.5f) / kShadowLayers - 0.5f);
		ImRect box = Expanded(ImRect(rect.Min + offset, rect.Max + offset), spread);
		if (box.GetWidth() <= 0.0f || box.GetHeight() <= 0.0f)
			continue;
		draw->AddRectFilled(box.Min, box.Max, layerColor, std::max(0.0f, rounding + spread));
	}
}

ImRect Bevel::Snapped(const ImRect& rect)
{
	return ImRect(std::round(rect.Min.x), std::round(rect.Min.y), std::round(rect.Max.x), std::round(rect.Max.y));
}

ImRect Bevel::Expanded(const ImRect& rect, float amount)
{
	return ImRect(rect.Min - ImVec2(amount, amount), rect.Max + ImVec2(amount, amount));
}

} // namespace gui::controls
