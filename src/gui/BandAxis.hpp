// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "wifi/Network.hpp"
#include <imgui.h>
#include <span>
#include <unordered_set>

namespace gui
{

// An AP's extent on a band's channel axis in slot units: slot i covers [i, i + 1). Values can be fractional
// (2.4 GHz slots are only 5 MHz wide) and can reach past the first or last slot.
struct SlotSpan
{
	// The whole occupied spectrum
	float lo;
	float hi;
	// The primary channel's slot
	float primaryLo;
	float primaryHi;
};

// One AP placed on the active band's channel axis
struct BandAp
{
	const wifi::Network* network;
	SlotSpan span;
};

// What every horizontal axis of the active band shares, whatever maps a position to X: the channel tick labels,
// scrolling, and the content width. X values are in px relative to the plot's content origin.
struct BandAxis
{
	// Minimum on-screen distance between neighbouring channels, in px at 1x scale. When the band has more channels
	// than fit at this width, the plot scrolls horizontally.
	static constexpr float kMinChannelStepWidth = 26.0f;

	std::span<const int> channels;
	// Primary channels of the APs on the band; their tick labels are highlighted
	std::unordered_set<int> primaryChannels;
	// Whole content width, margins included
	float plotWidth;
	// On-screen distance between neighbouring channels: the scroll step
	float channelStepWidth;

	[[nodiscard]] static std::unordered_set<int> PrimaryChannelsOf(std::span<const BandAp> aps);

	// One channel number centred on centerX, in a row starting at top: primary channels in the accent color and
	// semibold, the rest muted.
	void DrawTick(ImDrawList* draw, int channel, float centerX, float top, float rowHeight) const;

	// Scrolls the current window horizontally to centre [left, right], unless it is already fully visible.
	void ScrollIntoView(float left, float right) const;

	// Left/Right arrows and the mouse wheel scroll the current window horizontally by one channel.
	void HandleScrollInput() const;
};

} // namespace gui
