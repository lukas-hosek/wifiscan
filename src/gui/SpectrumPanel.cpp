// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SpectrumPanel.hpp"
#include "Fonts.hpp"
#include "ImGuiExtras.hpp"
#include <algorithm>
#include <array>
#include <imgui.h>
#include <optional>
#include <span>

namespace gui
{

namespace
{

// Same order as wifi::kSupportedBands
constexpr std::array<const char*, 3> kBandLabels{"2.4 GHz", "5 GHz", "6 GHz"};
// Same order as SpectrumPanel::DisplayMode
#ifdef WIFISCAN_RF
constexpr std::array<const char*, 3> kModeLabels{"Spectrum", "Spectrum+RF", "Lanes"};
#else
constexpr std::array<const char*, 2> kModeLabels{"Spectrum", "Lanes"};
#endif

// Width of the pinned column left of the plot, in px at 1x scale
constexpr float kGutterWidth = 40.0f;

#ifdef WIFISCAN_RF
// Gap between the toolbar's groups, in px at 1x scale
constexpr float kToolbarGap = 8.0f;
#endif

} // namespace

#ifdef WIFISCAN_RF
SpectrumPanel::SpectrumPanel(rf::SweepSession& sweepSession)
	: _sweepSession(sweepSession), _rfControls(sweepSession), _spectrumRfView(sweepSession)
{
}

void SpectrumPanel::ReleaseGpuResources() { _spectrumRfView.ReleaseGpuResources(); }

void SpectrumPanel::SyncRfSession()
{
	bool shown = IsRfMode();
	if (shown != _rfModeShown)
	{
		_sweepSession.SetActive(shown);
		_rfModeShown = shown;
	}
	wifi::Band band = ActiveBand();
	if (band != _sweepBand)
	{
		_sweepSession.SetBand(band);
		_sweepBand = band;
	}
	_spectrumRfView.SetDisplay(_rfControls.Display(band));
}
#endif

wifi::Band SpectrumPanel::ActiveBand() const { return wifi::kSupportedBands[static_cast<size_t>(_activeBandIndex)]; }

uint32_t SpectrumPanel::DisabledModes() const
{
#ifdef WIFISCAN_RF
	// Without a HackRF there is nothing to sweep. The mode stays selectable while it is shown, so an unplug doesn't
	// leave the toggle with no valid selection.
	if (!IsRfMode() && _sweepSession.GetStatus().state == rf::DeviceState::NoDevice)
		return 1u << static_cast<int>(DisplayMode::SpectrumRf);
#endif
	return 0;
}

void SpectrumPanel::HandleKeyboard()
{
#ifdef WIFISCAN_RF
	// The shortcuts would change the band or mode under the open settings
	if (_rfControls.IsPopoverOpen())
		return;
#endif

	int bandCount = static_cast<int>(wifi::kSupportedBands.size());
	if (ImGui::IsKeyPressed(ImGuiKey_Tab))
	{
		if (ImGui::GetIO().KeyShift)
			_activeBandIndex = (_activeBandIndex + bandCount - 1) % bandCount;
		else
			_activeBandIndex = (_activeBandIndex + 1) % bandCount;
	}

	if (ImGui::IsKeyPressed(ImGuiKey_M, false))
	{
		// Next mode, skipping disabled ones; the current mode is never disabled, so this ends.
		int modeCount = static_cast<int>(kModeLabels.size());
		uint32_t disabled = DisabledModes();
		do
			_modeIndex = (_modeIndex + 1) % modeCount;
		while ((disabled & (1u << _modeIndex)) != 0);
	}
}

void SpectrumPanel::RenderToolbar()
{
	// Also sizes the right-aligned mode toggle's width below, so both must be measured in this font.
	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kLargeSize);
	SegmentedControl("##band", std::span<const char* const>{kBandLabels}, _activeBandIndex);

	// The mode toggle sits at the right edge of the panel, in Spectrum+RF with the run toggle and cog left of it.
	float modeWidth = SegmentedControlWidth(std::span<const char* const>{kModeLabels});
	float rightGroupWidth = modeWidth;
#ifdef WIFISCAN_RF
	float gap = kToolbarGap * DpiScale();
	if (IsRfMode())
		rightGroupWidth += _rfControls.ButtonsWidth() + gap;
#endif
	ImGui::SameLine();
	float freeWidth = std::max(0.0f, ImGui::GetContentRegionAvail().x - rightGroupWidth);

#ifdef WIFISCAN_RF
	if (IsRfMode())
	{
		// The device status is centred in the space between the band toggle and the right group.
		ImVec2 lineStart = ImGui::GetCursorScreenPos();
		float height = SegmentedControlHeight();
		_rfControls.RenderStatus(
			ImVec2(lineStart.x + gap, lineStart.y), ImVec2(lineStart.x + freeWidth - gap, lineStart.y + height));
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + freeWidth);
		_rfControls.RenderButtons(ActiveBand());
		ImGui::SameLine(0.0f, gap);
		SegmentedControl("##mode", std::span<const char* const>{kModeLabels}, _modeIndex, DisabledModes());
		return;
	}
#endif

	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + freeWidth);
	SegmentedControl("##mode", std::span<const char* const>{kModeLabels}, _modeIndex, DisabledModes());
}

bool SpectrumPanel::FollowSelection(const std::vector<wifi::Network>& networks, const std::string& selectedBssid)
{
	if (selectedBssid == _lastSeenSelection || selectedBssid.empty())
		return false;

	auto selected = std::find_if(networks.begin(), networks.end(),
		[&](const wifi::Network& net)
		{
			return net._bssid == selectedBssid;
		});
	if (selected == networks.end())
		return false;

	auto band = std::find(wifi::kSupportedBands.begin(), wifi::kSupportedBands.end(), selected->_band);
	if (band != wifi::kSupportedBands.end())
		_activeBandIndex = static_cast<int>(band - wifi::kSupportedBands.begin());
	return true;
}

std::vector<BandAp> SpectrumPanel::CollectBandAps(
	const std::vector<wifi::Network>& networks, const wifi::ChannelPlan& plan)
{
	std::vector<BandAp> aps;
	for (const wifi::Network& net : networks)
	{
		// Channel numbers repeat across bands, so a lookup by number alone could place an AP from another band.
		if (net._band != plan.GetBand())
			continue;
		int primarySlot = plan.SlotOf(net._channel);
		std::optional<float> lo = plan.SlotPositionOf(net._frequencyLow, net._channelLow);
		std::optional<float> hi = plan.SlotPositionOf(net._frequencyHigh, net._channelHigh);
		if (primarySlot < 0 || !lo || !hi)
			continue;

		float primary = static_cast<float>(primarySlot);
		aps.push_back(BandAp{&net, SlotSpan{*lo, *hi, primary, primary + 1.0f}});
	}
	std::stable_sort(aps.begin(), aps.end(),
		[](const BandAp& a, const BandAp& b)
		{
			return a.network->_signalDbm > b.network->_signalDbm;
		});
	return aps;
}

IChannelView& SpectrumPanel::ActiveView()
{
	switch (static_cast<DisplayMode>(_modeIndex))
	{
	case DisplayMode::Lanes:
		return _lanesView;
#ifdef WIFISCAN_RF
	case DisplayMode::SpectrumRf:
		return _spectrumRfView;
#endif
	case DisplayMode::Spectrum:
		break;
	}
	return _spectrumView;
}

void SpectrumPanel::Render(const std::vector<wifi::Network>& networks, std::string& selectedBssid)
{
	HandleKeyboard();
	bool revealSelection = FollowSelection(networks, selectedBssid);
	RenderToolbar();
#ifdef WIFISCAN_RF
	SyncRfSession();
#endif

	wifi::ChannelPlan plan(ActiveBand());
	std::vector<BandAp> aps = CollectBandAps(networks, plan);

	// The selected AP is focused only while it is on the band being shown.
	const BandAp* focused = nullptr;
	if (!selectedBssid.empty())
	{
		auto it = std::find_if(aps.begin(), aps.end(),
			[&](const BandAp& ap)
			{
				return ap.network->_bssid == selectedBssid;
			});
		if (it != aps.end())
			focused = &*it;
	}

	float scale = DpiScale();
	float availHeight = ImGui::GetContentRegionAvail().y;
	float availWidth = ImGui::GetContentRegionAvail().x;
	float gutterWidth = kGutterWidth * scale;
	IChannelView& view = ActiveView();
	float rightGutterWidth = view.RightGutterWidth();

	// The plot is laid out before the gutters beside it: their labels must line up with the plot's visible height,
	// which is only known inside the plot window, once ImGui has decided whether it shows a scrollbar.
	ImVec2 bodyStart = ImGui::GetCursorPos();
	ImGui::SetCursorPos(ImVec2(bodyStart.x + gutterWidth, bodyStart.y));
	float plotHeight = availHeight;

	// One plot window for every mode, so switching modes keeps the horizontal scroll offset (the modes' axes
	// differ, so it lands near, not on, the same channels). Lanes mode can also scroll vertically; the Spectrum
	// modes never have content taller than the window. A negative width leaves room for a right gutter.
	if (ImGui::BeginChild(
			"plot", ImVec2(-rightGutterWidth, availHeight), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
	{
		// Excludes the horizontal scrollbar while there is one
		plotHeight = std::max(1.0f, ImGui::GetContentRegionAvail().y);

		view.RenderPlot(plan, aps, focused, plotHeight, revealSelection, selectedBssid);
	}
	ImGui::EndChild();

	constexpr ImGuiWindowFlags kGutterFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
	if (rightGutterWidth > 0.0f)
	{
		ImGui::SetCursorPos(ImVec2(bodyStart.x + availWidth - rightGutterWidth, bodyStart.y));
		ImGui::BeginChild("rightgutter", ImVec2(rightGutterWidth, availHeight), ImGuiChildFlags_None, kGutterFlags);
		view.RenderRightGutter(plotHeight);
		ImGui::EndChild();
	}

	ImGui::SetCursorPos(bodyStart);
	ImGui::BeginChild("gutter", ImVec2(gutterWidth, availHeight), ImGuiChildFlags_None, kGutterFlags);
	view.RenderGutter(plotHeight);
	ImGui::EndChild();

	_lastSeenSelection = selectedBssid;
}

} // namespace gui
