// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "RfDisplaySettings.hpp"
#include "rf/SweepSession.hpp"
#include <array>
#include <imgui.h>
#include <string>

namespace gui
{

// The Spectrum+RF toolbar controls: the device status in the middle, then a run toggle and a settings cog left of
// the mode toggle. The cog opens a popover with every HackRF setting in one column; changes apply live, so it has
// no OK button, only Defaults. Settings are kept per band.
class RfControls
{
public:
	explicit RfControls(rf::SweepSession& session) : _session(session) {}

	// Status dot and device name, centred within [min, max] (screen px) of the toolbar line
	void RenderStatus(ImVec2 min, ImVec2 max);

	// Width of the run toggle and the cog with the gap between them, in the current font
	[[nodiscard]] float ButtonsWidth() const;

	// The run toggle and the cog at the cursor, on one line, and the settings popover when the cog opened it
	void RenderButtons(wifi::Band band);

	// As of the last frame
	[[nodiscard]] bool IsPopoverOpen() const noexcept { return _popoverOpen; }

	[[nodiscard]] const RfDisplaySettings& Display(wifi::Band band) const;

private:
	// A round toolbar button as tall as the toggles: filled with the accent colour when on. Returns true when
	// clicked; centre receives its centre for the icon.
	static bool RoundButton(const char* id, bool on, ImVec2& centre);
	static void DrawRunIcon(ImDrawList* draw, ImVec2 centre, ImU32 color);
	static void DrawCogIcon(ImDrawList* draw, ImVec2 centre, ImU32 color);

	void RenderPopover(wifi::Band band, ImVec2 cogCentre, float cogRadius);
	// The popover edits copies of the band's settings and hands them to the session when they changed
	void RenderPopoverBody(wifi::Band band, ImVec2 cogCentre);
	void RenderPopoverHeader(const rf::SessionStatus& status);
	void RenderReceiverSection(rf::ReceiverSettings& receiver);
	void RenderSweepSection(wifi::Band band, rf::SweepResolution& resolution);
	void RenderDisplaySection(rf::BandSettings& settings, RfDisplaySettings& display, float sweepsPerSecond);
	void RenderPopoverFooter(
		wifi::Band band, rf::BandSettings& settings, RfDisplaySettings& display, float sweepsPerSecond);

	// The status dot's colour: green while sweeping, red on an error, grey otherwise
	[[nodiscard]] static ImU32 StateColor(rf::DeviceState state);
	// What the toolbar says about the device
	[[nodiscard]] std::string StatusText(const rf::SessionStatus& status);

	rf::SweepSession& _session;
	std::array<RfDisplaySettings, 3> _display{};
	bool _popoverOpen{false};
	// The device's name as last seen, so the toolbar keeps it while the device is closed
	std::string _boardName{"HackRF"};
};

} // namespace gui
