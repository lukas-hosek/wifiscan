// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "wifi/IScanner.hpp"
#include <imgui_bevel/ThemePicker.hpp>
#include <string>

namespace gui
{

// Bottom status line: scan status message + interface + key hints, and the theme picker at the right end.
// Mirrors tui::StatusBarPanel (src/tui/StatusBarPanel.hpp), which has no themes.
class StatusBarPanel
{
public:
	explicit StatusBarPanel(wifi::IScanner& scanner);

	void SetStatus(const std::string& msg);

	void Render();

private:
	wifi::IScanner& _scanner;

	// Human-readable status line updated after each scan
	std::string _statusMsg{"Scanning..."};

	bevel::ThemePicker _themePicker{"theme"};
};

} // namespace gui
