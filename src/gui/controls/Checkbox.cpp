// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Checkbox.hpp"
#include "Bevel.hpp"
#include "gui/ImGuiExtras.hpp"
#include "gui/Theme.hpp"
#include <cmath>

namespace gui::controls
{

namespace
{

using theme::UiColor;

// Layout in px at 1x scale, from the design
constexpr float kBoxSize = 16.0f;
constexpr float kCaptionGap = 8.0f;
// Between the box's edge and the check mark
constexpr float kCheckInset = 3.0f;

} // namespace

bool Checkbox::Render(bool& value, const char* caption)
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;

	float scale = DpiScale();
	float boxSize = std::round(kBoxSize * scale);
	float captionGap = std::round(kCaptionGap * scale);
	float height = Bevel::FieldHeight();
	ImVec2 captionSize = ImGui::CalcTextSize(caption);

	// The caption is part of the item, so clicking it toggles the box too
	ImVec2 origin = ImGui::GetCursorScreenPos();
	ImRect rect(origin, origin + ImVec2(boxSize + captionGap + captionSize.x, height));
	ImGuiID id = ImGui::GetID(_id.c_str());
	ImGui::ItemSize(rect);
	if (!ImGui::ItemAdd(rect, id))
		return false;

	bool hovered = false;
	bool held = false;
	bool pressed = ImGui::ButtonBehavior(rect, id, &hovered, &held);
	if (pressed)
		value = !value;

	ImDrawList* draw = window->DrawList;
	float boxTop = std::round(origin.y + (height - boxSize) * 0.5f);
	ImRect box(ImVec2(origin.x, boxTop), ImVec2(origin.x + boxSize, boxTop + boxSize));
	Bevel::DrawWell(draw, box, WellKind::Field);
	if (value)
	{
		float inset = std::round(kCheckInset * scale);
		ImGui::RenderCheckMark(
			draw, box.Min + ImVec2(inset, inset), theme::Color(UiColor::AccentText), boxSize - 2.0f * inset);
	}

	ImVec2 captionPos(box.Max.x + captionGap, std::round(origin.y + (height - captionSize.y) * 0.5f));
	draw->AddText(captionPos, theme::Color(hovered ? UiColor::PrimaryText : UiColor::DataValue), caption);
	return pressed;
}

} // namespace gui::controls
