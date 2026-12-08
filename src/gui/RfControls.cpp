// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "RfControls.hpp"
#include "Fonts.hpp"
#include "ImGuiExtras.hpp"
#include "Theme.hpp"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fmt/format.h>
#include <numbers>

namespace gui
{

namespace
{

using theme::UiColor;

constexpr const char* kPopoverId = "##rfsettings";

// Layout in px at 1x scale, from the design
constexpr float kButtonGap = 8.0f;
constexpr float kStatusDotRadius = 3.0f;
constexpr float kStatusDotGap = 6.0f;
constexpr float kPopoverWidth = 372.0f;
// Between the cog's bottom and the popover's top, room for the notch pointing at the cog
constexpr float kPopoverGap = 8.0f;
constexpr float kNotchSize = 6.0f;
constexpr ImVec2 kPopoverPadding{14.0f, 12.0f};
constexpr float kPopoverRounding = 6.0f;
// The controls start here, right of the labels
constexpr float kControlColumn = 138.0f;
constexpr ImVec2 kFramePadding{8.0f, 4.0f};
constexpr ImVec2 kItemSpacing{8.0f, 6.0f};
constexpr float kFrameRounding = 3.0f;
constexpr float kGrabMinSize = 10.0f;
constexpr float kTickHeight = 4.0f;

// History slider range, snapped to whole steps
constexpr int kHistoryMinSweeps = 50;
constexpr int kHistoryMaxSweeps = 2000;
constexpr int kHistoryStepSweeps = 50;

// dBFS offset stops
constexpr int kOffsetMinDb = -30;
constexpr int kOffsetMaxDb = 30;
constexpr int kOffsetStepDb = 5;

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

// "455 kHz", "1.67 MHz", "15 MHz"
std::string FormatFrequency(double hz)
{
	if (hz >= 1e6)
		return fmt::format("{:.3g} MHz", hz / 1e6);
	return fmt::format("{:.3g} kHz", hz / 1e3);
}

// ImGui treats the slider text as a printf format, so a literal % must be doubled
std::string AsFormat(const std::string& text)
{
	std::string format;
	for (char c : text)
	{
		format += c;
		if (c == '%')
			format += '%';
	}
	return format;
}

// The label in the left column, then the cursor at the control column with the rest of the width for the control
void BeginRow(const char* label)
{
	ImGui::AlignTextToFramePadding();
	ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::DataValue)));
	ImGui::TextUnformatted(label);
	ImGui::PopStyleColor();
	ImGui::SameLine(kControlColumn * DpiScale());
	ImGui::SetNextItemWidth(-FLT_MIN);
}

// Scaled to whole pixels. ImGui sizes windows in whole pixels, so fractional padding and spacing (at a 1.6 scale, say)
// leave the content of an auto-fitted list half a pixel taller than its window, which then shows a scrollbar.
ImVec2 ScaledPixels(ImVec2 size, float scale) { return ImVec2(std::round(size.x * scale), std::round(size.y * scale)); }

void SectionHeading(const char* title)
{
	fonts::ScopedFont font(fonts::FontStyle::SemiBold, fonts::kCaptionSize);
	ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::Muted)));
	ImGui::TextUnformatted(title);
	ImGui::PopStyleColor();
}

// A checkbox filled with the accent colour when on, as in the design (ImGui only draws a check mark), then caption.
// id must start with "###" so the changing caption keeps the same ImGui ID.
bool AccentCheckbox(const char* id, bool& value, const char* caption)
{
	ImU32 frame = theme::Color(value ? UiColor::Accent : UiColor::Surface);
	ImU32 hovered = value ? frame : theme::Color(UiColor::SurfaceHover);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, ToVec4(frame));
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ToVec4(hovered));
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ToVec4(hovered));
	ImGui::PushStyleColor(ImGuiCol_CheckMark, ToVec4(IM_COL32_BLACK));
	ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::DataValue)));
	std::string label = std::string(caption) + id;
	bool changed = ImGui::Checkbox(label.c_str(), &value);
	ImGui::PopStyleColor(5);
	return changed;
}

// A slider over stopCount discrete stops that shows text instead of the index. A float slider keeps the grab small;
// the value snaps to the nearest stop. With ticks, each stop gets a mark under the track.
bool StopSlider(const char* id, int& index, int stopCount, const std::string& text, bool ticks = false)
{
	float position = static_cast<float>(index);
	bool changed = ImGui::SliderFloat(id, &position, 0.0f, static_cast<float>(std::max(1, stopCount - 1)),
		AsFormat(text).c_str(), ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
	if (ticks && stopCount > 1)
	{
		ImVec2 min = ImGui::GetItemRectMin();
		ImVec2 max = ImGui::GetItemRectMax();
		float scale = DpiScale();
		// The grab's centre travels between these, so the ticks line up with where it stops
		float travelLeft = min.x + kGrabMinSize * 0.5f * scale + ImGui::GetStyle().GrabRounding;
		float travelRight = max.x - kGrabMinSize * 0.5f * scale - ImGui::GetStyle().GrabRounding;
		ImDrawList* draw = ImGui::GetWindowDrawList();
		for (int stop = 0; stop < stopCount; ++stop)
		{
			float x =
				travelLeft + (travelRight - travelLeft) * static_cast<float>(stop) / static_cast<float>(stopCount - 1);
			draw->AddLine(ImVec2(x, max.y - (kTickHeight + 3.0f) * scale), ImVec2(x, max.y - 3.0f * scale),
				theme::Color(UiColor::SurfaceActive), 2.0f * scale);
		}
	}
	int snapped = std::clamp(static_cast<int>(std::lround(position)), 0, stopCount - 1);
	changed = changed && snapped != index;
	index = snapped;
	return changed;
}

// Index of value in stops, or 0 when it isn't one of them
template <typename T> int IndexIn(std::span<const T> stops, T value)
{
	auto it = std::find(stops.begin(), stops.end(), value);
	return it == stops.end() ? 0 : static_cast<int>(it - stops.begin());
}

} // namespace

const RfDisplaySettings& RfControls::Display(wifi::Band band) const { return _display[wifi::SupportedBandIndex(band)]; }

ImU32 RfControls::StateColor(rf::DeviceState state)
{
	switch (state)
	{
	case rf::DeviceState::Sweeping:
		return theme::Color(UiColor::SignalStrong);
	case rf::DeviceState::Error:
		return theme::Color(UiColor::SignalWeak);
	case rf::DeviceState::NoDevice:
	case rf::DeviceState::Ready:
	case rf::DeviceState::Stopped:
		break;
	}
	return theme::Color(UiColor::Muted);
}

std::string RfControls::StatusText(const rf::SessionStatus& status)
{
	if (status.device)
		_boardName = status.device->boardName;
	switch (status.state)
	{
	case rf::DeviceState::NoDevice:
		return "No HackRF attached";
	case rf::DeviceState::Error:
		return status.lastError;
	case rf::DeviceState::Ready:
	case rf::DeviceState::Sweeping:
	case rf::DeviceState::Stopped:
		break;
	}
	return _boardName;
}

void RfControls::RenderStatus(ImVec2 min, ImVec2 max)
{
	if (max.x <= min.x)
		return;
	rf::SessionStatus status = _session.GetStatus();
	std::string text = StatusText(status);

	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
	float scale = DpiScale();
	ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
	float dotRadius = kStatusDotRadius * scale;
	float totalWidth = 2.0f * dotRadius + kStatusDotGap * scale + textSize.x;
	float left = std::max(min.x, (min.x + max.x - totalWidth) * 0.5f);
	float centreY = (min.y + max.y) * 0.5f;

	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->PushClipRect(min, max, true);
	draw->AddCircleFilled(ImVec2(left + dotRadius, centreY), dotRadius, StateColor(status.state));
	UiColor textColor = status.state == rf::DeviceState::Error ? UiColor::Warning : UiColor::DataValue;
	draw->AddText(ImVec2(left + 2.0f * dotRadius + kStatusDotGap * scale, centreY - textSize.y * 0.5f),
		theme::Color(textColor), text.c_str());
	draw->PopClipRect();

	// An error may be cut off in a narrow window; the tooltip has all of it
	if (status.state == rf::DeviceState::Error && ImGui::IsMouseHoveringRect(min, max) && ImGui::IsWindowHovered())
		ImGui::SetTooltip("%s", text.c_str());
}

float RfControls::ButtonsWidth() const { return 2.0f * SegmentedControlHeight() + kButtonGap * DpiScale(); }

bool RfControls::RoundButton(const char* id, bool on, ImVec2& centre)
{
	float diameter = SegmentedControlHeight();
	ImVec2 topLeft = ImGui::GetCursorScreenPos();
	bool pressed = ImGui::InvisibleButton(id, ImVec2(diameter, diameter));
	bool hovered = ImGui::IsItemHovered();
	centre = ImVec2(topLeft.x + diameter * 0.5f, topLeft.y + diameter * 0.5f);

	ImDrawList* draw = ImGui::GetWindowDrawList();
	float radius = diameter * 0.5f;
	if (on)
		draw->AddCircleFilled(centre, radius, theme::Color(UiColor::Accent));
	else
	{
		draw->AddCircleFilled(centre, radius, theme::Color(hovered ? UiColor::SurfaceHover : UiColor::Surface));
		draw->AddCircle(centre, radius - 0.5f, theme::Color(UiColor::Border), 0, DpiScale());
	}
	return pressed;
}

void RfControls::DrawRunIcon(ImDrawList* draw, ImVec2 centre, ImU32 color)
{
	float scale = DpiScale();
	// Optically centred: a triangle's mass sits left of its bounding box centre
	draw->AddTriangleFilled(ImVec2(centre.x - 3.5f * scale, centre.y - 4.5f * scale),
		ImVec2(centre.x + 4.5f * scale, centre.y), ImVec2(centre.x - 3.5f * scale, centre.y + 4.5f * scale), color);
}

void RfControls::DrawCogIcon(ImDrawList* draw, ImVec2 centre, ImU32 color)
{
	float scale = DpiScale();
	constexpr int kTeeth = 8;
	// A ring with eight square teeth around it
	draw->AddCircle(centre, 4.4f * scale, color, 0, 2.0f * scale);
	for (int tooth = 0; tooth < kTeeth; ++tooth)
	{
		float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(tooth) / kTeeth;
		ImVec2 direction(std::cos(angle), std::sin(angle));
		draw->AddLine(ImVec2(centre.x + direction.x * 5.0f * scale, centre.y + direction.y * 5.0f * scale),
			ImVec2(centre.x + direction.x * 7.2f * scale, centre.y + direction.y * 7.2f * scale), color, 2.4f * scale);
	}
}

void RfControls::RenderButtons(wifi::Band band)
{
	float scale = DpiScale();
	ImDrawList* draw = ImGui::GetWindowDrawList();

	bool running = _session.IsRunning();
	ImVec2 runCentre;
	if (RoundButton("##rfrun", running, runCentre))
		_session.SetRunning(!running);
	DrawRunIcon(draw, runCentre, running ? IM_COL32_BLACK : theme::Color(UiColor::Muted));
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip(running ? "Stop the sweep" : "Start the sweep");

	ImGui::SameLine(0.0f, kButtonGap * scale);
	ImVec2 cogCentre;
	// While the popover is open ImGui blocks hovering the cog, so clicking it then only closes the popover (on
	// mouse-down) and the release that follows can't press it and reopen it.
	if (RoundButton("##rfsettingsbutton", _popoverOpen, cogCentre))
		ImGui::OpenPopup(kPopoverId);
	DrawCogIcon(draw, cogCentre, _popoverOpen ? IM_COL32_BLACK : theme::Color(UiColor::Muted));

	RenderPopover(band, cogCentre, SegmentedControlHeight() * 0.5f);
}

void RfControls::RenderPopover(wifi::Band band, ImVec2 cogCentre, float cogRadius)
{
	float scale = DpiScale();
	// Hangs under the cog, its right edge on the panel's right content edge (the mode pill's right edge), so it covers
	// the far end of the chart rather than its middle. The notch still points at the cog.
	float rightEdge = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
	ImGui::SetNextWindowPos(ImVec2(rightEdge, cogCentre.y + cogRadius + kPopoverGap * scale), ImGuiCond_Always,
		ImVec2(1.0f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(kPopoverWidth * scale, 0.0f));

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ScaledPixels(kPopoverPadding, scale));
	ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, kPopoverRounding * scale);
	ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ScaledPixels(kFramePadding, scale));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ScaledPixels(kItemSpacing, scale));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, kFrameRounding * scale);
	ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 2.0f * scale);
	ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, kGrabMinSize * scale);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, ToVec4(theme::Color(UiColor::PopoverBg)));
	ImGui::PushStyleColor(ImGuiCol_Border, ToVec4(theme::Color(UiColor::BorderStrong)));
	ImGui::PushStyleColor(ImGuiCol_FrameBg, ToVec4(theme::Color(UiColor::Surface)));
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ToVec4(theme::Color(UiColor::SurfaceHover)));
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ToVec4(theme::Color(UiColor::SurfaceActive)));
	ImGui::PushStyleColor(ImGuiCol_SliderGrab, ToVec4(theme::Color(UiColor::Accent)));
	ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ToVec4(theme::Color(UiColor::Accent)));
	ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::PrimaryText)));
	constexpr int kStyleVarCount = 8;
	constexpr int kStyleColorCount = 8;

	_popoverOpen = ImGui::BeginPopup(kPopoverId);
	if (_popoverOpen)
	{
		RenderPopoverBody(band, cogCentre);
		ImGui::EndPopup();
	}

	ImGui::PopStyleColor(kStyleColorCount);
	ImGui::PopStyleVar(kStyleVarCount);
}

void RfControls::RenderPopoverBody(wifi::Band band, ImVec2 cogCentre)
{
	float scale = DpiScale();
	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kBodySize);

	// The notch pointing up at the cog, over the popover's border
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		float top = ImGui::GetWindowPos().y;
		float notch = kNotchSize * scale;
		draw->PushClipRectFullScreen();
		draw->AddTriangleFilled(ImVec2(cogCentre.x - notch, top + 1.0f), ImVec2(cogCentre.x, top - notch),
			ImVec2(cogCentre.x + notch, top + 1.0f), theme::Color(UiColor::PopoverBg));
		draw->AddLine(ImVec2(cogCentre.x - notch, top), ImVec2(cogCentre.x, top - notch),
			theme::Color(UiColor::BorderStrong), 1.0f);
		draw->AddLine(ImVec2(cogCentre.x, top - notch), ImVec2(cogCentre.x + notch, top),
			theme::Color(UiColor::BorderStrong), 1.0f);
		draw->PopClipRect();
	}

	if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		ImGui::CloseCurrentPopup();

	rf::SessionStatus status = _session.GetStatus();
	const rf::BandSettings before = _session.GetBandSettings(band);
	rf::BandSettings settings = before;
	RfDisplaySettings& display = _display[wifi::SupportedBandIndex(band)];
	float sweepsPerSecond = status.state == rf::DeviceState::Sweeping ? _session.SweepsPerSecond() : 0.0f;

	RenderPopoverHeader(status);
	ImGui::Separator();
	RenderReceiverSection(settings.receiver);
	ImGui::Separator();
	RenderSweepSection(band, settings.resolution);
	ImGui::Separator();
	RenderDisplaySection(settings, display, sweepsPerSecond);
	ImGui::Separator();
	RenderPopoverFooter(band, settings, display, sweepsPerSecond);

	if (settings != before)
		_session.SetBandSettings(band, settings);
}

void RfControls::RenderPopoverHeader(const rf::SessionStatus& status)
{
	float scale = DpiScale();
	ImDrawList* draw = ImGui::GetWindowDrawList();
	std::string name = StatusText(status);
	if (status.state == rf::DeviceState::Error)
		name = _boardName;

	ImVec2 cursor = ImGui::GetCursorScreenPos();
	float lineHeight = ImGui::GetTextLineHeight();
	float dotRadius = kStatusDotRadius * scale;
	draw->AddCircleFilled(
		ImVec2(cursor.x + dotRadius, cursor.y + lineHeight * 0.5f), dotRadius, StateColor(status.state));
	ImGui::Dummy(ImVec2(2.0f * dotRadius, lineHeight));
	ImGui::SameLine(0.0f, kStatusDotGap * scale);
	{
		fonts::ScopedFont font(fonts::FontStyle::SemiBold, fonts::kBodySize);
		ImGui::TextUnformatted(name.c_str());
	}

	if (status.device)
	{
		std::string identity = fmt::format("fw {} · …{}", status.device->firmwareVersion, status.device->serialSuffix);
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		float width = ImGui::CalcTextSize(identity.c_str()).x;
		ImGui::SameLine(std::max(0.0f, ImGui::GetWindowContentRegionMax().x - width));
		ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::Muted)));
		ImGui::TextUnformatted(identity.c_str());
		ImGui::PopStyleColor();
	}

	if (status.state == rf::DeviceState::Error && !status.lastError.empty())
	{
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::Warning)));
		ImGui::TextWrapped("%s", status.lastError.c_str());
		ImGui::PopStyleColor();
	}
}

void RfControls::RenderReceiverSection(rf::ReceiverSettings& receiver)
{
	const rf::DeviceLimits& limits = _session.Limits();

	SectionHeading("RECEIVER");

	BeginRow("RF amp");
	AccentCheckbox("###rfamp", receiver.rfAmp, receiver.rfAmp ? "on" : "off");

	BeginRow("LNA (IF) gain");
	int lnaIndex = receiver.lnaGainDb / limits.lnaStepDb;
	if (StopSlider("##lna", lnaIndex, limits.lnaMaxDb / limits.lnaStepDb + 1, fmt::format("{} dB", receiver.lnaGainDb)))
		receiver.lnaGainDb = lnaIndex * limits.lnaStepDb;

	BeginRow("VGA (BB) gain");
	int vgaIndex = receiver.vgaGainDb / limits.vgaStepDb;
	if (StopSlider("##vga", vgaIndex, limits.vgaMaxDb / limits.vgaStepDb + 1, fmt::format("{} dB", receiver.vgaGainDb)))
		receiver.vgaGainDb = vgaIndex * limits.vgaStepDb;

	// Auto picks the widest filter that still rejects the 20 Msps capture's aliases: the largest at or below 3/4 of
	// the sample rate.
	uint32_t autoFilterHz = limits.basebandFiltersHz.front();
	for (uint32_t filterHz : limits.basebandFiltersHz)
		if (filterHz <= limits.sampleRateHz * 3 / 4)
			autoFilterHz = filterHz;
	std::string autoLabel = "Auto · " + FormatFrequency(autoFilterHz);
	BeginRow("Baseband filter");
	std::string preview = receiver.basebandFilterHz == 0 ? autoLabel : FormatFrequency(receiver.basebandFilterHz);
	if (ImGui::BeginCombo("##bbfilter", preview.c_str()))
	{
		if (ImGui::Selectable(autoLabel.c_str(), receiver.basebandFilterHz == 0))
			receiver.basebandFilterHz = 0;
		for (uint32_t filterHz : limits.basebandFiltersHz)
			if (ImGui::Selectable(FormatFrequency(filterHz).c_str(), receiver.basebandFilterHz == filterHz))
				receiver.basebandFilterHz = filterHz;
		ImGui::EndCombo();
	}

	BeginRow("Antenna power");
	AccentCheckbox("###antennapower", receiver.antennaPower, receiver.antennaPower ? "on" : "off");
	ImGui::SameLine();
	{
		// It puts DC on the antenna port, which can damage a passive antenna's preamp or a DC-shorted antenna
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::Warning)));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("3.3 V on the port");
		ImGui::PopStyleColor();
	}
}

void RfControls::RenderSweepSection(wifi::Band band, rf::SweepResolution& resolution)
{
	const rf::DeviceLimits& limits = _session.Limits();

	SectionHeading("SWEEP");

	BeginRow("Dwell per step");
	int dwellIndex = IndexIn(limits.blocksPerStepStops, resolution.blocksPerStep);
	uint32_t samples = static_cast<uint32_t>(resolution.blocksPerStep) * limits.samplesPerBlock;
	double dwellMs = 1000.0 * samples / limits.sampleRateHz;
	if (StopSlider("##dwell", dwellIndex, static_cast<int>(limits.blocksPerStepStops.size()),
			fmt::format("{} samples · {:.2f} ms", samples, dwellMs), true))
		resolution.blocksPerStep = limits.blocksPerStepStops[static_cast<size_t>(dwellIndex)];

	// Only the resolutions whose bin count fits the persistence texture
	auto binWidthLabel = [&](int fftSize)
	{
		return fmt::format("{} · {} bins", FormatFrequency(static_cast<double>(limits.sampleRateHz) / fftSize),
			_session.BinCountOf(band, fftSize));
	};
	BeginRow("Bin width (RBW)");
	if (ImGui::BeginCombo("##rbw", binWidthLabel(resolution.fftSize).c_str()))
	{
		for (int fftSize : limits.fftSizes)
		{
			if (_session.BinCountOf(band, fftSize) > rf::SweepSession::kMaxBinCount)
				continue;
			if (ImGui::Selectable(binWidthLabel(fftSize).c_str(), resolution.fftSize == fftSize))
				resolution.fftSize = fftSize;
		}
		ImGui::EndCombo();
	}
}

void RfControls::RenderDisplaySection(rf::BandSettings& settings, RfDisplaySettings& display, float sweepsPerSecond)
{
	SectionHeading("DISPLAY");

	BeginRow("History");
	int historyIndex = (settings.historySweeps - kHistoryMinSweeps) / kHistoryStepSweeps;
	int historyStops = (kHistoryMaxSweeps - kHistoryMinSweeps) / kHistoryStepSweeps + 1;
	std::string historyText = sweepsPerSecond > 0.0f
		? fmt::format("{} sweeps · {:.1f} s", settings.historySweeps, settings.historySweeps / sweepsPerSecond)
		: fmt::format("{} sweeps", settings.historySweeps);
	if (StopSlider("##history", historyIndex, historyStops, historyText))
		settings.historySweeps = kHistoryMinSweeps + historyIndex * kHistoryStepSweeps;

	BeginRow("Colour map");
	int colormapIndex = static_cast<int>(display.colormap);
	if (ImGui::BeginCombo("##colormap", kColormapNames[static_cast<size_t>(colormapIndex)]))
	{
		for (size_t i = 0; i < kColormapNames.size(); ++i)
			if (ImGui::Selectable(kColormapNames[i], static_cast<int>(i) == colormapIndex))
				display.colormap = static_cast<Colormap>(i);
		ImGui::EndCombo();
	}

	BeginRow("dBFS offset");
	int offsetIndex = (display.dbfsOffsetDb - kOffsetMinDb) / kOffsetStepDb;
	std::string offsetText =
		display.dbfsOffsetDb == 0 ? std::string("0 dB") : fmt::format("{:+} dB", display.dbfsOffsetDb);
	if (StopSlider("##dbfsoffset", offsetIndex, (kOffsetMaxDb - kOffsetMinDb) / kOffsetStepDb + 1, offsetText))
		display.dbfsOffsetDb = kOffsetMinDb + offsetIndex * kOffsetStepDb;
}

void RfControls::RenderPopoverFooter(
	wifi::Band band, rf::BandSettings& settings, RfDisplaySettings& display, float sweepsPerSecond)
{
	// sweepsPerSecond is 0 unless a sweep is running
	int steps = _session.StepCountOf(band);
	std::string summary = sweepsPerSecond > 0.0f ? fmt::format("{} steps · ≈ {:.0f} sweeps/s", steps, sweepsPerSecond)
												 : fmt::format("{} steps", steps);
	{
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		ImGui::AlignTextToFramePadding();
		ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Color(UiColor::Muted)));
		ImGui::TextUnformatted(summary.c_str());
		ImGui::PopStyleColor();
	}

	const char* kDefaultsLabel = "Defaults";
	float buttonWidth = ImGui::CalcTextSize(kDefaultsLabel).x + 2.0f * ImGui::GetStyle().FramePadding.x;
	ImGui::SameLine(std::max(0.0f, ImGui::GetWindowContentRegionMax().x - buttonWidth));
	if (ImGui::Button(kDefaultsLabel))
	{
		settings = _session.DefaultBandSettings(band);
		display = RfDisplaySettings{};
	}
}

} // namespace gui
