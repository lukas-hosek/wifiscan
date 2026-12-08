// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "BandAxis.hpp"
#include "Fonts.hpp"
#include "Theme.hpp"
#include <string>

namespace gui
{

std::unordered_set<int> BandAxis::PrimaryChannelsOf(std::span<const BandAp> aps)
{
	std::unordered_set<int> primary;
	for (const BandAp& ap : aps)
		primary.insert(ap.network->_channel);
	return primary;
}

void BandAxis::DrawTick(ImDrawList* draw, int channel, float centerX, float top, float rowHeight) const
{
	bool isPrimary = primaryChannels.contains(channel);
	fonts::ScopedFont font(isPrimary ? fonts::FontStyle::SemiBold : fonts::FontStyle::Regular, fonts::kSmallSize);

	std::string label = std::to_string(channel);
	ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
	ImU32 color = theme::Color(isPrimary ? theme::UiColor::Accent : theme::UiColor::Muted);
	draw->AddText(ImVec2(centerX - textSize.x * 0.5f, top + (rowHeight - textSize.y) * 0.5f), color, label.c_str());
}

void BandAxis::ScrollIntoView(float left, float right) const
{
	float visibleWidth =
		ImGui::GetWindowWidth() - (ImGui::GetScrollMaxY() > 0.0f ? ImGui::GetStyle().ScrollbarSize : 0.0f);
	float scrollX = ImGui::GetScrollX();
	if (left >= scrollX && right <= scrollX + visibleWidth)
		return;
	ImGui::SetScrollX((left + right) * 0.5f - visibleWidth * 0.5f);
}

void BandAxis::HandleScrollInput() const
{
	// The arrow keys are a global shortcut, not tied to the plot having focus.
	if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true))
		ImGui::SetScrollX(ImGui::GetScrollX() + channelStepWidth);
	if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true))
		ImGui::SetScrollX(ImGui::GetScrollX() - channelStepWidth);

	// Most mice have no horizontal wheel, so the vertical wheel scrolls the channels while the plot has nothing to
	// scroll vertically. Lanes mode with more lanes than fit keeps the wheel for its vertical scroll.
	const ImGuiIO& io = ImGui::GetIO();
	if (io.MouseWheel != 0.0f && !io.KeyShift && !io.KeyCtrl && ImGui::GetScrollMaxY() == 0.0f &&
		ImGui::IsWindowHovered())
		ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseWheel * channelStepWidth);
}

} // namespace gui
