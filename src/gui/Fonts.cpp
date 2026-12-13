// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "Fonts.hpp"
#include "gui/EmbeddedFonts.hpp"
#include <imgui_bevel/DefaultFonts.hpp>
#include <imgui_bevel/Style.hpp>

namespace gui::fonts
{

namespace
{

ImFont* italicFont = nullptr;

} // namespace

void Load()
{
	// imgui-bevel's Regular is added first, which makes it ImGui's default font. Its faces are also the ones the
	// bevelled controls draw with.
	bevel::LoadDefaultFonts();
	italicFont = bevel::AddEmbeddedFont(JetBrainsMonoItalicTtf());
}

ImFont* Get(FontStyle style)
{
	const bevel::Fonts& bevelFonts = bevel::GetStyle().fonts;
	switch (style)
	{
	case FontStyle::Regular:
		return bevelFonts.regular;
	case FontStyle::SemiBold:
		return bevelFonts.semiBold;
	case FontStyle::Italic:
		return italicFont;
	}
	return bevelFonts.regular;
}

ScopedFont::ScopedFont(FontStyle style, float size) { ImGui::PushFont(Get(style), size); }

ScopedFont::~ScopedFont() { ImGui::PopFont(); }

} // namespace gui::fonts
