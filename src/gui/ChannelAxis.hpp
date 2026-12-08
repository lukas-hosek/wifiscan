// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "BandAxis.hpp"
#include "wifi/ChannelPlan.hpp"

namespace gui
{

// The active band's channel axis in slots, one per listed channel, channelStepWidth px each (Lanes mode). An empty
// margin of padSlots precedes the first slot and follows the last one, so spans reaching past the band's edge
// channels (2.4 GHz channels 1 and 13/14) are drawn whole.
struct ChannelAxis : BandAxis
{
	float padSlots;

	// Slots as wide as the available width allows, but no narrower than kMinChannelStepWidth
	[[nodiscard]] static ChannelAxis Fit(
		const wifi::ChannelPlan& plan, std::span<const BandAp> aps, float availableWidth);

	[[nodiscard]] float SlotX(float slot) const { return (slot + padSlots) * channelStepWidth; }

	// The AP's occupied range clipped to the plot. Empty (left >= right) when it lies entirely off the axis.
	[[nodiscard]] float ClippedLeft(const SlotSpan& span) const;
	[[nodiscard]] float ClippedRight(const SlotSpan& span) const;

	// Channel numbers centred in their slots, in a row starting at top
	void DrawTicks(ImDrawList* draw, ImVec2 origin, float top, float rowHeight) const;
};

} // namespace gui
