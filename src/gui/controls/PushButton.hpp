// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <imgui.h>
#include <string>

namespace gui::controls
{

// A raised key standing on its own, such as Defaults: a form field's height, its label in the small font
class PushButton
{
public:
	// The label doubles as the ImGui id, so it must be unique within the window
	explicit PushButton(std::string label) : _label(std::move(label)) {}

	// At the cursor; returns true when clicked
	bool Render();

	[[nodiscard]] ImVec2 Size() const;

private:
	std::string _label;
};

} // namespace gui::controls
