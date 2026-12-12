// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "LanesView.hpp"
#include "SpectrumView.hpp"
#include "controls/SegmentedControl.hpp"
#include "wifi/ChannelPlan.hpp"
#include "wifi/Network.hpp"
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#ifdef WIFISCAN_RF
#include "RfControls.hpp"
#include "SpectrumRfView.hpp"
#include "rf/SweepSession.hpp"
#endif

namespace gui
{

// Every AP of one band, shown in one of the modes: Spectrum (signal humps), Spectrum+RF (the humps over measured RF,
// when built with HackRF support) or Lanes (packed bars plus a congestion row). The panel owns the band and mode
// toggles, the scrolling windows and following the shared selection; the active IChannelView does the drawing.
class SpectrumPanel
{
public:
#ifdef WIFISCAN_RF
	explicit SpectrumPanel(rf::SweepSession& sweepSession);

	// Frees GL resources. Call while the GL context still exists.
	void ReleaseGpuResources();
#endif

	void Render(const std::vector<wifi::Network>& networks, std::string& selectedBssid);

private:
	// The display modes, in the order of the mode toggle
	enum class DisplayMode
	{
		Spectrum,
#ifdef WIFISCAN_RF
		SpectrumRf,
#endif
		Lanes
	};

	// The toggles' labels: the band toggle's in the order of wifi::kSupportedBands, the mode toggle's in the order of
	// DisplayMode
	[[nodiscard]] static std::span<const char* const> BandLabels();
	[[nodiscard]] static std::span<const char* const> ModeLabels();

	// Tab / Shift+Tab cycle the band, M cycles the mode (global shortcuts).
	void HandleKeyboard();
	void RenderToolbar();

	// When the selection changed outside this panel (e.g. a table row), switch to the selected AP's band. Returns
	// true when the selected AP should be scrolled into view.
	[[nodiscard]] bool FollowSelection(const std::vector<wifi::Network>& networks, const std::string& selectedBssid);

	// The APs that sit on the plan's axis, strongest first
	[[nodiscard]] static std::vector<BandAp> CollectBandAps(
		const std::vector<wifi::Network>& networks, const wifi::ChannelPlan& plan);

	[[nodiscard]] IChannelView& ActiveView();
	[[nodiscard]] wifi::Band ActiveBand() const;

	// Bit i set = mode i can't be chosen right now
	[[nodiscard]] uint32_t DisabledModes() const;

#ifdef WIFISCAN_RF
	[[nodiscard]] bool IsRfMode() const { return _modeIndex == static_cast<int>(DisplayMode::SpectrumRf); }

	// Tells the session whether Spectrum+RF is shown and which band to sweep, and hands the view this band's display
	// settings
	void SyncRfSession();
#endif

	// Index into wifi::kSupportedBands; the band toggle edits it in place, so it is the single source of truth.
	int _activeBandIndex{0};
	// DisplayMode as an index, for the same reason
	int _modeIndex{static_cast<int>(DisplayMode::Spectrum)};
	// The selection as of the end of the last frame. Changes made by this panel's own views are already in it,
	// so only changes from elsewhere are followed.
	std::string _lastSeenSelection;

	controls::SegmentedControl _bandToggle{"band", BandLabels()};
	controls::SegmentedControl _modeToggle{"mode", ModeLabels()};

	SpectrumView _spectrumView;
	LanesView _lanesView;

#ifdef WIFISCAN_RF
	rf::SweepSession& _sweepSession;
	RfControls _rfControls;
	SpectrumRfView _spectrumRfView;
	// What the session was last told
	bool _rfModeShown{false};
	wifi::Band _sweepBand{wifi::Band::GHz2_4};
#endif
};

} // namespace gui
