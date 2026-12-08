// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "ChannelAxis.hpp"
#include "ImGuiExtras.hpp"
#include <algorithm>

namespace gui
{

ChannelAxis ChannelAxis::Fit(const wifi::ChannelPlan& plan, std::span<const BandAp> aps, float availableWidth)
{
	std::span<const int> channels = plan.Channels();
	float padSlots = plan.EdgeOverhangSlots();
	float totalSlots = static_cast<float>(std::max<size_t>(1, channels.size())) + 2.0f * padSlots;
	float slotWidth = std::max(kMinChannelStepWidth * DpiScale(), availableWidth / totalSlots);

	ChannelAxis axis;
	axis.channels = channels;
	axis.primaryChannels = PrimaryChannelsOf(aps);
	axis.plotWidth = slotWidth * totalSlots;
	axis.channelStepWidth = slotWidth;
	axis.padSlots = padSlots;
	return axis;
}

float ChannelAxis::ClippedLeft(const SlotSpan& span) const { return std::max(0.0f, SlotX(span.lo)); }

float ChannelAxis::ClippedRight(const SlotSpan& span) const { return std::min(plotWidth, SlotX(span.hi)); }

void ChannelAxis::DrawTicks(ImDrawList* draw, ImVec2 origin, float top, float rowHeight) const
{
	for (size_t slot = 0; slot < channels.size(); ++slot)
		DrawTick(draw, channels[slot], origin.x + SlotX(static_cast<float>(slot) + 0.5f), top, rowHeight);
}

} // namespace gui
