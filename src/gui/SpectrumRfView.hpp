// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "PersistenceTexture.hpp"
#include "RfDisplaySettings.hpp"
#include "SpectrumView.hpp"
#include "rf/SweepSession.hpp"
#include <string>

namespace gui
{

// Spectrum+RF mode: the Spectrum chart over a persistence heat map of the measured RF, i.e. how often each frequency
// reached each level over the last N sweeps. The humps become outlines so the heat map shows through, and a second
// gutter on the right carries the RF's dBFS scale on the same grid lines. The part of the band above the SDR's rated
// range is hatched.
class SpectrumRfView final : public SpectrumView
{
public:
	explicit SpectrumRfView(rf::SweepSession& session) : _session(session) {}

	// The active band's display settings; set before each frame
	void SetDisplay(const RfDisplaySettings& display) { _display = display; }

	// Frees the heat map texture. Needs the GL context current.
	void ReleaseGpuResources() { _texture.Release(); }

	void RenderGutter(float plotHeight) override;
	[[nodiscard]] float RightGutterWidth() const override;
	void RenderRightGutter(float plotHeight) override;

protected:
	[[nodiscard]] HumpStyle Humps() const override;
	// The heat map's colormaps show density as brightness against black
	[[nodiscard]] bool KeepsPlotDark() const override { return true; }
	void DrawUnderlay(
		ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry) override;

private:
	void DrawPersistence(ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry);
	void DrawRatedLimit(ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry);

	// The unit under a gutter's labels, just below the baseline
	static void DrawUnitCaption(ImDrawList* draw, ImVec2 position, const char* unit, ImU32 color);

	rf::SweepSession& _session;
	RfDisplaySettings _display;
	rf::PersistenceSnapshot _snapshot;
	PersistenceTexture _texture;
	// The device's name as last seen, for the rated-range label while it is closed
	std::string _boardName{"HackRF"};
};

} // namespace gui
