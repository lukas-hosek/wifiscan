// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <imgui.h>

namespace gui::controls
{

// A child window framed by an etched groove, for the main window's panes. It begins the child on construction and
// ends it on destruction, so the pane's content goes in the scope between.
class EtchedPanel
{
public:
	// size as for ImGui::BeginChild: 0 fills the available space, a negative value leaves that much of it free
	EtchedPanel(const char* id, ImVec2 size);
	~EtchedPanel();
	EtchedPanel(const EtchedPanel&) = delete;
	EtchedPanel& operator=(const EtchedPanel&) = delete;
};

} // namespace gui::controls
