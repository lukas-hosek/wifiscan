// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "FrequencyAxis.hpp"
#include "ImGuiExtras.hpp"
#include <algorithm>

namespace gui
{

FrequencyAxis FrequencyAxis::Fit(const wifi::ChannelPlan& plan, std::span<const BandAp> aps, float availableWidth)
{
	wifi::FrequencyRange span = plan.FrequencySpan();
	auto spacingMhz = static_cast<float>(plan.ChannelSpacingMhz());
	float spanMhz = std::max(1.0f, static_cast<float>(span.highMhz) - static_cast<float>(span.lowMhz));
	float pxPerMhz = std::max(kMinChannelStepWidth * DpiScale() / spacingMhz, availableWidth / spanMhz);

	FrequencyAxis axis;
	axis.channels = plan.Channels();
	axis.primaryChannels = PrimaryChannelsOf(aps);
	axis.plotWidth = spanMhz * pxPerMhz;
	axis.channelStepWidth = spacingMhz * pxPerMhz;
	axis.band = plan.GetBand();
	axis.lowMhz = static_cast<float>(span.lowMhz);
	axis.highMhz = static_cast<float>(span.highMhz);
	axis.pxPerMhz = pxPerMhz;
	return axis;
}

float FrequencyAxis::ClippedLeft(float rangeLowMhz) const { return std::max(0.0f, XOf(rangeLowMhz)); }

float FrequencyAxis::ClippedRight(float rangeHighMhz) const { return std::min(plotWidth, XOf(rangeHighMhz)); }

void FrequencyAxis::DrawTicks(ImDrawList* draw, ImVec2 origin, float top, float rowHeight) const
{
	for (int channel : channels)
	{
		auto centreMhz = static_cast<float>(wifi::ChannelToFreq(channel, band));
		DrawTick(draw, channel, origin.x + XOf(centreMhz), top, rowHeight);
	}
}

} // namespace gui
