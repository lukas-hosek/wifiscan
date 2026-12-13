// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "ApLabel.hpp"
#include "FrequencyAxis.hpp"
#include "IChannelView.hpp"
#include <vector>

namespace gui
{

// Spectrum mode, on a frequency axis: each AP is a translucent hump over the spectrum it occupies, its plateau at the
// AP's signal strength, labelled "SSID dBm". Labels are placed so they never overlap; one pushed away from its peak
// gets a leader line back down to it. Clicking a label focuses that AP and fades the others.
//
// A subclass can draw a layer under the chart (DrawUnderlay) and restyle the humps (Humps), which is how
// Spectrum+RF puts measured RF behind the same chart.
class SpectrumView : public IChannelView
{
public:
	void RenderGutter(float plotHeight) override;
	void RenderPlot(const wifi::ChannelPlan& plan, std::span<const BandAp> aps, const BandAp* focused, float plotHeight,
		bool revealFocused, std::string& selectedBssid) override;

protected:
	// dBm range of the vertical axis, and the grid step
	static constexpr int kAxisTopDbm = -10;
	static constexpr int kAxisBottomDbm = -90;
	static constexpr int kGridStepDbm = 20;
	// Layout in px at 1x scale
	static constexpr float kTickRowHeight = 18.0f;
	static constexpr float kGutterLabelInset = 6.0f;

	// Vertical layout in px relative to the top of the plot
	struct ChartGeometry
	{
		float chartTop;
		// The bottom line of the dBm axis, where humps stand and the channel ticks start
		float baseline;

		// Clamped to the axis, so an AP off the scale sits on its edge
		[[nodiscard]] float YOf(int signalDbm) const;
		// The same scale extended beyond the axis, for layers that are clipped to it instead
		[[nodiscard]] float YOfUnclamped(float dbm) const;
	};

	struct HumpStyle
	{
		float fillAlpha;
		float focusedFillAlpha;
		float strokeAlpha;
	};

	[[nodiscard]] static ChartGeometry Geometry(float plotHeight);

	[[nodiscard]] virtual HumpStyle Humps() const;

	// True keeps the plot (the area above the baseline) dark under a light theme too, on its own dark backdrop and in
	// the dark colours, for an underlay made for a black background
	[[nodiscard]] virtual bool KeepsPlotDark() const { return false; }

	// Drawn first, under the grid and the humps. origin is the plot's content origin, as for everything else.
	virtual void DrawUnderlay(
		ImDrawList* /*draw*/, ImVec2 /*origin*/, const FrequencyAxis& /*axis*/, const ChartGeometry& /*geometry*/)
	{
	}

private:
	// A label box after placement, in px relative to the plot's content origin
	struct PlacedLabel
	{
		const BandAp* ap;
		ApLabel text;
		ImVec2 min;
		ImVec2 max;
		// Where its leader line meets the hump
		float anchorX;
		float peakY;
	};

	// Greedy placement, weakest AP first: each label starts just above its peak and climbs over any label it
	// collides with, so where two labels compete for space the stronger AP's ends up above. Returned in placement
	// order, which is also the draw order.
	[[nodiscard]] static std::vector<PlacedLabel> PlaceLabels(
		const FrequencyAxis& axis, std::span<const BandAp> aps, const ChartGeometry& geometry);

	static void DrawGrid(ImDrawList* draw, ImVec2 origin, float plotWidth, const ChartGeometry& geometry);
	static void DrawHump(ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const BandAp& ap,
		const ChartGeometry& geometry, const HumpStyle& style, bool isFocused, float alpha);
	// The vertical line from a label pushed off its peak back down to the peak; nothing when it sits on the peak
	static void DrawLeader(ImDrawList* draw, ImVec2 origin, const PlacedLabel& label, float alpha);
	static void DrawLabelBox(ImDrawList* draw, ImVec2 origin, const PlacedLabel& label, float alpha);
};

} // namespace gui
