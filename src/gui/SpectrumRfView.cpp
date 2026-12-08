// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "SpectrumRfView.hpp"
#include "Fonts.hpp"
#include "ImGuiExtras.hpp"
#include "Theme.hpp"
#include <algorithm>
#include <fmt/format.h>

namespace gui
{

namespace
{

using theme::UiColor;

// Layout in px at 1x scale
constexpr float kRightGutterWidth = 40.0f;
// Gap between the baseline and a gutter's unit caption
constexpr float kUnitCaptionGap = 6.0f;
// Horizontal distance between the hatch lines over the out-of-range part
constexpr float kHatchSpacing = 10.0f;
constexpr float kLimitLabelPadX = 6.0f;
constexpr float kLimitLabelPadY = 3.0f;
constexpr float kLimitLabelInset = 4.0f;
constexpr float kLimitLabelRounding = 3.0f;
constexpr float kLimitLabelBackgroundAlpha = 0.8f;

// Outlines only, slightly translucent, so the heat map shows through the humps
constexpr float kRfHumpStrokeAlpha = 0.9f;

constexpr double kHzPerMhz = 1e6;

} // namespace

SpectrumView::HumpStyle SpectrumRfView::Humps() const { return HumpStyle{0.0f, 0.0f, kRfHumpStrokeAlpha}; }

float SpectrumRfView::RightGutterWidth() const { return kRightGutterWidth * DpiScale(); }

void SpectrumRfView::DrawUnitCaption(ImDrawList* draw, ImVec2 position, const char* unit, ImU32 color)
{
	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kCaptionSize);
	draw->AddText(position, color, unit);
}

void SpectrumRfView::RenderGutter(float plotHeight)
{
	SpectrumView::RenderGutter(plotHeight);

	// With two scales side by side, each gutter names its unit
	ImDrawList* draw = ImGui::GetWindowDrawList();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	float width = ImGui::GetContentRegionAvail().x;
	float scale = DpiScale();
	ChartGeometry geometry = Geometry(plotHeight);
	float textWidth = 0.0f;
	{
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kCaptionSize);
		textWidth = ImGui::CalcTextSize("dBm").x;
	}
	DrawUnitCaption(draw,
		ImVec2(
			pos.x + width - kGutterLabelInset * scale - textWidth, pos.y + geometry.baseline + kUnitCaptionGap * scale),
		"dBm", theme::Color(UiColor::Muted));
}

void SpectrumRfView::RenderRightGutter(float plotHeight)
{
	ImDrawList* draw = ImGui::GetWindowDrawList();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	float scale = DpiScale();
	ChartGeometry geometry = Geometry(plotHeight);
	ImU32 rfColor = theme::Color(UiColor::RfAccent);

	draw->AddLine(ImVec2(pos.x, pos.y), ImVec2(pos.x, pos.y + geometry.baseline), theme::Color(UiColor::Border), 1.0f);

	// The same grid lines as the dBm axis, labelled in dBFS
	{
		fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kSmallSize);
		for (int dbm = kAxisTopDbm; dbm >= kAxisBottomDbm; dbm -= kGridStepDbm)
		{
			// Nothing reads above full scale, so a large positive offset leaves those grid lines unlabelled
			int dbfs = dbm + _display.dbfsOffsetDb;
			if (dbfs > 0)
				continue;
			std::string label = std::to_string(dbfs);
			ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
			float y = pos.y + geometry.YOf(dbm);
			draw->AddText(ImVec2(pos.x + kGutterLabelInset * scale, y - textSize.y * 0.5f), rfColor, label.c_str());
		}
	}
	DrawUnitCaption(draw,
		ImVec2(pos.x + kGutterLabelInset * scale, pos.y + geometry.baseline + kUnitCaptionGap * scale), "dBFS",
		rfColor);
}

void SpectrumRfView::DrawUnderlay(
	ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry)
{
	DrawPersistence(draw, origin, axis, geometry);
	DrawRatedLimit(draw, origin, axis, geometry);
}

void SpectrumRfView::DrawPersistence(
	ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry)
{
	_session.CopyPersistence(_snapshot);
	_texture.Update(_snapshot, _display.colormap);
	if (_texture.IsEmpty())
		return;

	// The sweep covers whole tuning steps, a little past the band's channels; the clip trims it to the plot.
	auto lowMhz = static_cast<float>(static_cast<double>(_snapshot.lowHz) / kHzPerMhz);
	auto highMhz = static_cast<float>(
		(static_cast<double>(_snapshot.lowHz) + _snapshot.columns * _snapshot.binWidthHz) / kHzPerMhz);

	// Texel row 0 starts at the histogram's top level. On the shared grid dBm = dBFS - offset, so the whole texture
	// slides with the offset instead of being rebuilt.
	float offset = static_cast<float>(_display.dbfsOffsetDb);
	float topDbfs = rf::PersistenceHistogram::kTopLevelDbfs;
	float bottomDbfs = topDbfs - static_cast<float>(rf::PersistenceHistogram::kLevelCount);
	ImVec2 imageMin(origin.x + axis.XOf(lowMhz), origin.y + geometry.YOfUnclamped(topDbfs - offset));
	ImVec2 imageMax(origin.x + axis.XOf(highMhz), origin.y + geometry.YOfUnclamped(bottomDbfs - offset));

	draw->PushClipRect(ImVec2(origin.x, origin.y + geometry.chartTop),
		ImVec2(origin.x + axis.plotWidth, origin.y + geometry.baseline), true);
	draw->AddImage(ImTextureRef(_texture.Id()), imageMin, imageMax);
	draw->PopClipRect();
}

void SpectrumRfView::DrawRatedLimit(
	ImDrawList* draw, ImVec2 origin, const FrequencyAxis& axis, const ChartGeometry& geometry)
{
	auto ratedMaxMhz = static_cast<float>(_session.Limits().ratedMaxMhz);
	if (axis.highMhz <= ratedMaxMhz)
		return;

	float scale = DpiScale();
	float left = origin.x + std::max(0.0f, axis.XOf(ratedMaxMhz));
	float right = origin.x + axis.plotWidth;
	float top = origin.y;
	float bottom = origin.y + geometry.baseline;

	// Diagonal hatch lines rising to the right, clipped to the out-of-range part
	ImU32 hatchColor = theme::Color(UiColor::RfLimitHatch);
	float height = bottom - top;
	draw->PushClipRect(ImVec2(left, top), ImVec2(right, bottom), true);
	for (float x = left - height; x < right; x += kHatchSpacing * scale)
		draw->AddLine(ImVec2(x, bottom), ImVec2(x + height, top), hatchColor, scale);
	draw->PopClipRect();
	draw->AddLine(ImVec2(left, top), ImVec2(left, bottom), theme::Color(UiColor::RfLimitEdge), scale);

	if (std::optional<rf::DeviceInfo> device = _session.GetStatus().device)
		_boardName = device->boardName;
	std::string label = fmt::format("{}: rated to {:g} GHz", _boardName, ratedMaxMhz / 1000.0f);

	fonts::ScopedFont font(fonts::FontStyle::Regular, fonts::kCaptionSize);
	ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
	ImVec2 boxMin(left + kLimitLabelInset * scale, bottom - textSize.y - 2.0f * kLimitLabelPadY * scale - scale);
	ImVec2 boxMax(
		boxMin.x + textSize.x + 2.0f * kLimitLabelPadX * scale, boxMin.y + textSize.y + 2.0f * kLimitLabelPadY * scale);
	draw->AddRectFilled(boxMin, boxMax,
		theme::WithAlpha(theme::Color(UiColor::AppBackground), kLimitLabelBackgroundAlpha),
		kLimitLabelRounding * scale);
	draw->AddText(ImVec2(boxMin.x + kLimitLabelPadX * scale, boxMin.y + kLimitLabelPadY * scale),
		theme::Color(UiColor::Muted), label.c_str());
}

} // namespace gui
