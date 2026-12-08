// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "BandAxis.hpp"
#include "wifi/ChannelPlan.hpp"

namespace gui
{

// The active band's axis linear in frequency (Spectrum mode), from the band's FrequencySpan: the lowest to the
// highest frequency any operating channel of the band can occupy. Channel ticks sit at the channels' centre
// frequencies, so irregular spacing (2.4 GHz channel 14, the 5 GHz gaps) is shown as it is. It maps MHz, not
// networks, so anything measured in frequency can be drawn on it.
struct FrequencyAxis : BandAxis
{
	wifi::Band band;
	float lowMhz;
	float highMhz;
	float pxPerMhz;

	// As wide as the available width allows, but with neighbouring channels no closer than kMinChannelStepWidth
	[[nodiscard]] static FrequencyAxis Fit(
		const wifi::ChannelPlan& plan, std::span<const BandAp> aps, float availableWidth);

	[[nodiscard]] float XOf(float mhz) const { return (mhz - lowMhz) * pxPerMhz; }
	[[nodiscard]] float MhzAtX(float x) const { return lowMhz + x / pxPerMhz; }

	// The range [lowMhz, highMhz] clipped to the plot. Empty (left >= right) when it lies entirely off the axis.
	[[nodiscard]] float ClippedLeft(float rangeLowMhz) const;
	[[nodiscard]] float ClippedRight(float rangeHighMhz) const;

	// Channel numbers centred on their centre frequencies, in a row starting at top
	void DrawTicks(ImDrawList* draw, ImVec2 origin, float top, float rowHeight) const;
};

} // namespace gui
