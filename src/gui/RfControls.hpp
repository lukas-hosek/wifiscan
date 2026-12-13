// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "RfDisplaySettings.hpp"
#include "rf/SweepSession.hpp"
#include "utils/RateMeter.hpp"
#include <array>
#include <imgui.h>
#include <imgui_bevel/Checkbox.hpp>
#include <imgui_bevel/ComboBox.hpp>
#include <imgui_bevel/KeyGroup.hpp>
#include <imgui_bevel/Popover.hpp>
#include <imgui_bevel/PushButton.hpp>
#include <imgui_bevel/StopSlider.hpp>
#include <string>

namespace gui
{

// The Spectrum+RF toolbar controls: the device status in the middle, then a run toggle and a settings cog left of
// the mode toggle. The cog opens a popover with every HackRF setting in one column; changes apply live, so it has
// no OK button, only Defaults. Settings are kept per band.
class RfControls
{
public:
	explicit RfControls(rf::SweepSession& session);

	// Status dot and device name, centred within [min, max] (screen px) of the toolbar line. While sweeping it is
	// followed by the CPU load and dropped blocks, with the details in a tooltip.
	void RenderStatus(ImVec2 min, ImVec2 max);

	// Width of the trough holding the run toggle and the cog, in the current font
	[[nodiscard]] float ButtonsWidth() const { return _sweepKeys.Width(); }

	// The run toggle and the cog at the cursor, on one line, and the settings popover when the cog opened it
	void RenderButtons(wifi::Band band);

	// As of the last frame
	[[nodiscard]] bool IsPopoverOpen() const noexcept { return _popover.IsOpen(); }

	[[nodiscard]] const RfDisplaySettings& Display(wifi::Band band) const;

private:
	// The keys of _sweepKeys
	enum SweepKey : size_t
	{
		RunKey,
		SettingsKey,
	};

	static void DrawRunIcon(ImDrawList* draw, const ImRect& key, ImU32 color);
	static void DrawCogIcon(ImDrawList* draw, const ImRect& key, ImU32 color);

	// The popover edits copies of the band's settings and hands them to the session when they changed
	void RenderPopoverBody(wifi::Band band);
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
	// The process's CPU load, rounded, or a dash until measured
	[[nodiscard]] std::string ProcessLoadText() const;
	void RenderStatsTooltip(const rf::StreamStats& stream) const;

	rf::SweepSession& _session;
	std::array<RfDisplaySettings, 3> _display{};

	bevel::KeyGroup _sweepKeys;
	bevel::Popover _popover;
	bevel::Checkbox _rfAmp{"rfamp"};
	bevel::StopSlider _lnaGain{"lna"};
	bevel::StopSlider _vgaGain{"vga"};
	bevel::ComboBox _basebandFilter{"bbfilter"};
	bevel::Checkbox _antennaPower{"antennapower"};
	bevel::StopSlider _dwell{"dwell", true};
	bevel::ComboBox _binWidth{"rbw"};
	bevel::StopSlider _history{"history"};
	bevel::ComboBox _colormap{"colormap"};
	bevel::StopSlider _dbfsOffset{"dbfsoffset"};
	bevel::PushButton _defaults{"Defaults"};

	// The whole process's CPU time, fed every frame
	utils::RateMeter _processCpu;

	// The device's name as last seen, so the toolbar keeps it while the device is closed
	std::string _boardName{"HackRF"};
};

} // namespace gui
