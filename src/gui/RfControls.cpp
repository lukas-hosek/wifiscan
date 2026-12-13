// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "RfControls.hpp"
#include "Fonts.hpp"
#include "ImGuiExtras.hpp"
#include "Theme.hpp"
#include <algorithm>
#include <cmath>
#include <fmt/format.h>
#include <numbers>
#include <span>
#include <thread>
#include <vector>

namespace gui
{

namespace
{

using theme::UiColor;

constexpr const char* kPopoverId = "##rfsettings";

// Layout in px at 1x scale, from the design
constexpr float kStatusDotRadius = 3.0f;
constexpr float kStatusDotGap = 6.0f;
constexpr float kPopoverWidth = 372.0f;
constexpr float kStatsGap = 14.0f;

// How long "dropped" stays highlighted after the count grew
constexpr auto kDropHighlight = std::chrono::seconds(3);

// History slider range, snapped to whole steps
constexpr int kHistoryMinSweeps = 50;
constexpr int kHistoryMaxSweeps = 2000;
constexpr int kHistoryStepSweeps = 50;

// dBFS offset stops
constexpr int kOffsetMinDb = -30;
constexpr int kOffsetMaxDb = 30;
constexpr int kOffsetStepDb = 5;

// "455 kHz", "1.67 MHz", "15 MHz"
std::string FormatFrequency(double hz)
{
	if (hz >= 1e6)
		return fmt::format("{:.3g} MHz", hz / 1e6);
	return fmt::format("{:.3g} kHz", hz / 1e3);
}

// Index of value in stops, or 0 when it isn't one of them
template <typename T> int IndexIn(std::span<const T> stops, T value)
{
	auto it = std::find(stops.begin(), stops.end(), value);
	return it == stops.end() ? 0 : static_cast<int>(it - stops.begin());
}

} // namespace

RfControls::RfControls(rf::SweepSession& session)
	: _session(session), _sweepKeys("rfkeys", {{"run", DrawRunIcon}, {"settings", DrawCogIcon}}),
	  _popover(kPopoverId, kPopoverWidth)
{
}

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

std::string RfControls::ProcessLoadText() const
{
	std::optional<double> cpuNsPerSecond = _processCpu.PerSecond();
	return cpuNsPerSecond ? fmt::format("{:.0f}%", utils::CpuLoadPercent(*cpuNsPerSecond)) : std::string("–");
}

void RfControls::RenderStatus(ImVec2 min, ImVec2 max)
{
	_processCpu.Update(utils::ProcessCpuTimeNs());
	if (max.x <= min.x)
		return;
	rf::SessionStatus status = _session.GetStatus();
	std::string text = StatusText(status);

	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
	float scale = DpiScale();
	ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
	float dotRadius = kStatusDotRadius * scale;
	float totalWidth = 2.0f * dotRadius + kStatusDotGap * scale + textSize.x;

	// The stats follow the name and are centred with it as one group
	std::string cpuText;
	std::string dropText;
	bool recentDrop = false;
	if (status.stream)
	{
		cpuText = fmt::format("CPU {} · ", ProcessLoadText());
		dropText = fmt::format("{} dropped", status.stream->blocksDropped);
		recentDrop = status.stream->lastDropTime &&
			std::chrono::steady_clock::now() - *status.stream->lastDropTime < kDropHighlight;
		totalWidth += kStatsGap * scale + ImGui::CalcTextSize(cpuText.c_str()).x +
			ImGui::CalcTextSize(dropText.c_str()).x;
	}

	float left = std::max(min.x, (min.x + max.x - totalWidth) * 0.5f);
	float centreY = (min.y + max.y) * 0.5f;
	float textTop = centreY - textSize.y * 0.5f;

	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->PushClipRect(min, max, true);
	draw->AddCircleFilled(ImVec2(left + dotRadius, centreY), dotRadius, StateColor(status.state));
	UiColor textColor = status.state == rf::DeviceState::Error ? UiColor::Warning : UiColor::DataValue;
	float textLeft = left + 2.0f * dotRadius + kStatusDotGap * scale;
	draw->AddText(ImVec2(textLeft, textTop), theme::Color(textColor), text.c_str());
	if (status.stream)
	{
		float statsLeft = textLeft + textSize.x + kStatsGap * scale;
		draw->AddText(ImVec2(statsLeft, textTop), theme::Color(UiColor::Muted), cpuText.c_str());
		statsLeft += ImGui::CalcTextSize(cpuText.c_str()).x;
		draw->AddText(ImVec2(statsLeft, textTop), theme::Color(recentDrop ? UiColor::Warning : UiColor::Muted),
			dropText.c_str());
	}
	draw->PopClipRect();

	if (!ImGui::IsMouseHoveringRect(min, max) || !ImGui::IsWindowHovered())
		return;
	// An error may be cut off in a narrow window; the tooltip has all of it
	if (status.state == rf::DeviceState::Error)
		ImGui::SetTooltip("%s", text.c_str());
	else if (status.stream)
		RenderStatsTooltip(*status.stream);
}

void RfControls::RenderStatsTooltip(const rf::StreamStats& stream) const
{
	auto rate = [](std::optional<double> perSecond, const char* unit)
	{
		return perSecond ? fmt::format("{:.0f} {}", *perSecond, unit) : std::string("–");
	};
	auto load = [](std::optional<double> percent)
	{
		return percent ? fmt::format("{:.0f}% of a core", *percent) : std::string("–");
	};

	std::optional<double> processLoad;
	if (std::optional<double> cpuNsPerSecond = _processCpu.PerSecond())
		processLoad = utils::CpuLoadPercent(*cpuNsPerSecond);
	float sweepsPerSecond = _session.SweepsPerSecond();

	const std::array<std::array<std::string, 2>, 6> rows{{
		{"Process CPU", fmt::format("{} ({} cores)", load(processLoad), std::thread::hardware_concurrency())},
		{"Stream thread", load(stream.streamThreadLoadPercent)},
		{"Blocks received", rate(stream.blocksPerSecond, "/s")},
		{"Blocks dropped", fmt::format("{} of {}", stream.blocksDropped, stream.blocksReceived + stream.blocksDropped)},
		{"Device overruns", stream.deviceShortfalls ? fmt::format("{}", *stream.deviceShortfalls) : "n/a (firmware)"},
		{"Sweeps", sweepsPerSecond > 0.0f ? fmt::format("{:.1f} /s", sweepsPerSecond) : std::string("–")},
	}};

	ImGui::BeginTooltip();
	if (ImGui::BeginTable("##streamstats", 2))
	{
		for (const auto& [label, value] : rows)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Muted));
			ImGui::TextUnformatted(label.c_str());
			ImGui::PopStyleColor();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(value.c_str());
		}
		ImGui::EndTable();
	}
	ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Muted));
	ImGui::TextUnformatted("Counts since the sweep started. The stream thread runs the FFTs;\n"
						   "near 100% it can't keep up and blocks are dropped.");
	ImGui::PopStyleColor();
	ImGui::EndTooltip();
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
	bool running = _session.IsRunning();
	uint32_t onMask = (running ? 1u << RunKey : 0u) | (_popover.IsOpen() ? 1u << SettingsKey : 0u);
	// While the popover is open ImGui blocks hovering the cog, so clicking it then only closes the popover (on
	// mouse-down) and the release that follows can't press it and reopen it.
	int clicked = _sweepKeys.Render(onMask);
	if (clicked == RunKey)
		_session.SetRunning(!running);
	else if (clicked == SettingsKey)
		_popover.Open();
	if (_sweepKeys.HoveredKey() == RunKey)
		ImGui::SetTooltip(running ? "Stop the sweep" : "Start the sweep");

	if (_popover.Begin(_sweepKeys.KeyRect(SettingsKey)))
	{
		RenderPopoverBody(band);
		_popover.End();
	}
}

void RfControls::RenderPopoverBody(wifi::Band band)
{
	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kBodySize);

	rf::SessionStatus status = _session.GetStatus();
	const rf::BandSettings before = _session.GetBandSettings(band);
	rf::BandSettings settings = before;
	RfDisplaySettings& display = _display[wifi::SupportedBandIndex(band)];
	float sweepsPerSecond = status.state == rf::DeviceState::Sweeping ? _session.SweepsPerSecond() : 0.0f;

	RenderPopoverHeader(status);
	controls::Popover::Rule();
	RenderReceiverSection(settings.receiver);
	controls::Popover::Rule();
	RenderSweepSection(band, settings.resolution);
	controls::Popover::Rule();
	RenderDisplaySection(settings, display, sweepsPerSecond);
	controls::Popover::Rule();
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
		ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Muted));
		ImGui::TextUnformatted(identity.c_str());
		ImGui::PopStyleColor();
	}

	if (status.state == rf::DeviceState::Error && !status.lastError.empty())
	{
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Warning));
		ImGui::TextWrapped("%s", status.lastError.c_str());
		ImGui::PopStyleColor();
	}
}

void RfControls::RenderReceiverSection(rf::ReceiverSettings& receiver)
{
	using controls::Popover;
	const rf::DeviceLimits& limits = _session.Limits();

	Popover::Section("RECEIVER");

	Popover::Row("RF amp");
	_rfAmp.Render(receiver.rfAmp, receiver.rfAmp ? "on" : "off");

	Popover::Row("LNA (IF) gain");
	int lnaIndex = receiver.lnaGainDb / limits.lnaStepDb;
	if (_lnaGain.Render(lnaIndex, limits.lnaMaxDb / limits.lnaStepDb + 1, fmt::format("{} dB", receiver.lnaGainDb)))
		receiver.lnaGainDb = lnaIndex * limits.lnaStepDb;

	Popover::Row("VGA (BB) gain");
	int vgaIndex = receiver.vgaGainDb / limits.vgaStepDb;
	if (_vgaGain.Render(vgaIndex, limits.vgaMaxDb / limits.vgaStepDb + 1, fmt::format("{} dB", receiver.vgaGainDb)))
		receiver.vgaGainDb = vgaIndex * limits.vgaStepDb;

	// Auto picks the widest filter that still rejects the 20 Msps capture's aliases: the largest at or below 3/4 of
	// the sample rate. It is option 0, stored as 0 Hz; the device's filters follow it.
	uint32_t autoFilterHz = limits.basebandFiltersHz.front();
	for (uint32_t filterHz : limits.basebandFiltersHz)
		if (filterHz <= limits.sampleRateHz * 3 / 4)
			autoFilterHz = filterHz;
	std::vector<std::string> filterOptions{"Auto · " + FormatFrequency(autoFilterHz)};
	for (uint32_t filterHz : limits.basebandFiltersHz)
		filterOptions.push_back(FormatFrequency(filterHz));
	int filterIndex =
		receiver.basebandFilterHz == 0 ? 0 : 1 + IndexIn(limits.basebandFiltersHz, receiver.basebandFilterHz);
	Popover::Row("Baseband filter");
	if (_basebandFilter.Render(filterIndex, filterOptions))
		receiver.basebandFilterHz =
			filterIndex == 0 ? 0 : limits.basebandFiltersHz[static_cast<size_t>(filterIndex - 1)];

	Popover::Row("Antenna power");
	_antennaPower.Render(receiver.antennaPower, receiver.antennaPower ? "on" : "off");
	ImGui::SameLine();
	{
		// It puts DC on the antenna port, which can damage a passive antenna's preamp or a DC-shorted antenna
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Warning));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("3.3 V on the port");
		ImGui::PopStyleColor();
	}
}

void RfControls::RenderSweepSection(wifi::Band band, rf::SweepResolution& resolution)
{
	using controls::Popover;
	const rf::DeviceLimits& limits = _session.Limits();

	Popover::Section("SWEEP");

	Popover::Row("Dwell per step");
	int dwellIndex = IndexIn(limits.blocksPerStepStops, resolution.blocksPerStep);
	uint32_t samples = static_cast<uint32_t>(resolution.blocksPerStep) * limits.samplesPerBlock;
	double dwellMs = 1000.0 * samples / limits.sampleRateHz;
	if (_dwell.Render(dwellIndex, static_cast<int>(limits.blocksPerStepStops.size()),
			fmt::format("{} samples · {:.2f} ms", samples, dwellMs)))
		resolution.blocksPerStep = limits.blocksPerStepStops[static_cast<size_t>(dwellIndex)];

	// Only the resolutions whose bin count fits the persistence texture
	std::vector<int> fftSizes;
	std::vector<std::string> binWidthOptions;
	for (int fftSize : limits.fftSizes)
	{
		int binCount = _session.BinCountOf(band, fftSize);
		if (binCount > rf::SweepSession::kMaxBinCount)
			continue;
		fftSizes.push_back(fftSize);
		binWidthOptions.push_back(
			fmt::format("{} · {} bins", FormatFrequency(static_cast<double>(limits.sampleRateHz) / fftSize), binCount));
	}
	int binWidthIndex = IndexIn(std::span<const int>(fftSizes), resolution.fftSize);
	Popover::Row("Bin width (RBW)");
	if (_binWidth.Render(binWidthIndex, binWidthOptions))
		resolution.fftSize = fftSizes[static_cast<size_t>(binWidthIndex)];
}

void RfControls::RenderDisplaySection(rf::BandSettings& settings, RfDisplaySettings& display, float sweepsPerSecond)
{
	using controls::Popover;

	Popover::Section("DISPLAY");

	Popover::Row("History");
	int historyIndex = (settings.historySweeps - kHistoryMinSweeps) / kHistoryStepSweeps;
	int historyStops = (kHistoryMaxSweeps - kHistoryMinSweeps) / kHistoryStepSweeps + 1;
	std::string historyText = sweepsPerSecond > 0.0f
		? fmt::format("{} sweeps · {:.1f} s", settings.historySweeps, settings.historySweeps / sweepsPerSecond)
		: fmt::format("{} sweeps", settings.historySweeps);
	if (_history.Render(historyIndex, historyStops, historyText))
		settings.historySweeps = kHistoryMinSweeps + historyIndex * kHistoryStepSweeps;

	Popover::Row("Colour map");
	static const std::vector<std::string> kColormapOptions(kColormapNames.begin(), kColormapNames.end());
	int colormapIndex = static_cast<int>(display.colormap);
	if (_colormap.Render(colormapIndex, kColormapOptions))
		display.colormap = static_cast<Colormap>(colormapIndex);

	Popover::Row("dBFS offset");
	int offsetIndex = (display.dbfsOffsetDb - kOffsetMinDb) / kOffsetStepDb;
	std::string offsetText =
		display.dbfsOffsetDb == 0 ? std::string("0 dB") : fmt::format("{:+} dB", display.dbfsOffsetDb);
	if (_dbfsOffset.Render(offsetIndex, (kOffsetMaxDb - kOffsetMinDb) / kOffsetStepDb + 1, offsetText))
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
		ImGui::PushStyleColor(ImGuiCol_Text, theme::Color(UiColor::Muted));
		ImGui::TextUnformatted(summary.c_str());
		ImGui::PopStyleColor();
	}

	ImGui::SameLine(std::max(0.0f, ImGui::GetWindowContentRegionMax().x - _defaults.Size().x));
	if (_defaults.Render())
	{
		settings = _session.DefaultBandSettings(band);
		display = RfDisplaySettings{};
	}
}

} // namespace gui
