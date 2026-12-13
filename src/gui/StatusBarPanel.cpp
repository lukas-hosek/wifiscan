// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "StatusBarPanel.hpp"
#include "ImGuiExtras.hpp"
#include "Theme.hpp"
#include <cmath>
#include <imgui.h>

namespace gui
{

namespace
{

// Between the table pane above and the top of the picker's trough, in px at 1x scale, so the trough clears the pane's
// etched edge
constexpr float kPickerTopGap = 2.0f;

} // namespace

StatusBarPanel::StatusBarPanel(wifi::IScanner& scanner) : _scanner(scanner) {}

void StatusBarPanel::SetStatus(const std::string& msg) { _statusMsg = msg; }

void StatusBarPanel::Render()
{
	static constexpr const char* kHints =
		"[q] quit   [Tab] band   [m] mode   [Up/Down] table   [Left/Right] spectrum   "
		"[click header] sort";

	auto toVec = [](ImU32 c)
	{
		return ImGui::ColorConvertU32ToFloat4(c);
	};

	ImGui::PushStyleColor(ImGuiCol_Text, toVec(theme::Color(theme::UiColor::StatusText)));
	ImGui::TextUnformatted(_statusMsg.c_str());
	ImGui::PopStyleColor();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, toVec(theme::Color(theme::UiColor::DataValue)));
	ImGui::Text("  iface: %s", _scanner.GetInterface().c_str());
	ImGui::PopStyleColor();

	// The theme picker sits at the right end. Its key fits the strip the status line already has, the item spacing
	// above the line included, so the bar doesn't grow: a small key, but a key the design knows.
	float spacingY = ImGui::GetStyle().ItemSpacing.y;
	float pickerTopGap = std::round(kPickerTopGap * DpiScale());
	_themePicker.SetHeight(ImGui::GetTextLineHeight() + spacingY - pickerTopGap);
	float pickerWidth = _themePicker.Width();

	// The key hints go right-aligned to the picker's left, and only when they fit
	float spacingX = ImGui::GetStyle().ItemSpacing.x;
	float hintWidth = ImGui::CalcTextSize(kHints).x;
	float avail = ImGui::GetContentRegionAvail().x - pickerWidth - spacingX;
	if (avail > hintWidth)
	{
		ImGui::SameLine(ImGui::GetCursorPosX() + avail - hintWidth);
		ImGui::PushStyleColor(ImGuiCol_Text, toVec(theme::Color(theme::UiColor::ShortcutHint)));
		ImGui::TextUnformatted(kHints);
		ImGui::PopStyleColor();
	}

	ImGui::SameLine();
	float lineTop = ImGui::GetCursorScreenPos().y;
	float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
	ImGui::SetCursorScreenPos(ImVec2(right - pickerWidth, lineTop - spacingY + pickerTopGap));
	int picked = _themePicker.Render(theme::CurrentIndex());
	if (picked >= 0)
		theme::Apply(static_cast<size_t>(picked));
	if (_themePicker.IsHovered())
		ImGui::SetTooltip("Colour theme");
}

} // namespace gui
