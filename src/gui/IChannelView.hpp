// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "BandAxis.hpp"
#include "wifi/ChannelPlan.hpp"
#include <span>
#include <string>

namespace gui
{

// One way of drawing a band's APs (Spectrum or Lanes mode). SpectrumPanel owns the band, the scrolling windows and
// the selection; a view lays out its own horizontal axis and draws inside the windows the panel opens.
class IChannelView
{
public:
	virtual ~IChannelView() = default;

	// The pinned column left of the plot (dBm axis or row captions), drawn into a child window at its cursor.
	// plotHeight is the visible plot height without the horizontal scrollbar, the same value RenderPlot gets.
	virtual void RenderGutter(float plotHeight) = 0;

	// Width of a second pinned column right of the plot, in px (DPI-scaled); 0 for none
	[[nodiscard]] virtual float RightGutterWidth() const { return 0.0f; }

	// Draws that column into a child window at its cursor. Only called when RightGutterWidth() is non-zero.
	virtual void RenderRightGutter(float /*plotHeight*/) {}

	// Draws the APs of the plan's band inside the plot's scrolling child window, starting at the cursor, and handles
	// its horizontal scroll input. aps is sorted strongest
	// first; focused is the selected AP when it is on this band. A click on an AP toggles selectedBssid. With
	// revealFocused set, the view scrolls the focused AP into sight if it isn't already.
	virtual void RenderPlot(const wifi::ChannelPlan& plan, std::span<const BandAp> aps, const BandAp* focused,
		float plotHeight, bool revealFocused, std::string& selectedBssid) = 0;
};

} // namespace gui
