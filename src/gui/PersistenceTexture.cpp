// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#include "PersistenceTexture.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace gui
{

namespace
{

constexpr int kLevels = rf::PersistenceHistogram::kLevelCount;

// The weakest colours sit almost on the background, so even a single hit uses a few steps up the map
constexpr int kMinColorStep = 2;

} // namespace

void PersistenceTexture::Colorize(const rf::PersistenceSnapshot& snapshot, Colormap colormap)
{
	std::span<const ImU32> steps = ColormapSteps(colormap);
	int columns = snapshot.columns;
	_pixels.assign(static_cast<size_t>(columns) * kLevels, IM_COL32(0, 0, 0, 0));

	for (int column = 0; column < columns; ++column)
	{
		// Log scale against the column's own hits: a level the spectrum sits at all the time and one it touches once
		// in a while both stay visible. Per column, as the tunings overlap: some columns get twice the hits of others.
		uint32_t columnHits = snapshot.columnHits[static_cast<size_t>(column)];
		if (columnHits == 0)
			continue;
		float norm = std::log1p(static_cast<float>(columnHits));
		const uint32_t* counts = snapshot.counts.data() + static_cast<size_t>(column) * kLevels;
		for (int level = 0; level < kLevels; ++level)
		{
			// Blurred one level up and down, as in the design, so a signal jittering by a dB reads as one band
			float value = 0.5f * static_cast<float>(counts[level]);
			if (level > 0)
				value += 0.25f * static_cast<float>(counts[level - 1]);
			if (level + 1 < kLevels)
				value += 0.25f * static_cast<float>(counts[level + 1]);
			if (value <= 0.0f)
				continue;
			float t = std::min(1.0f, std::log1p(value) / norm);
			int step = std::max(kMinColorStep, static_cast<int>(std::lround(t * (kColormapSteps - 1))));
			_pixels[static_cast<size_t>(level) * columns + column] = steps[static_cast<size_t>(step)];
		}
	}
}

void PersistenceTexture::Update(const rf::PersistenceSnapshot& snapshot, Colormap colormap)
{
	if (_uploaded && snapshot.generation == _generation && colormap == _colormap)
		return;
	_generation = snapshot.generation;
	_colormap = colormap;
	_uploaded = true;

	auto columns = static_cast<size_t>(snapshot.columns);
	if (snapshot.columns <= 0 || snapshot.counts.size() < columns * kLevels || snapshot.columnHits.size() < columns)
	{
		_width = 0;
		return;
	}

	Colorize(snapshot, colormap);

	// Leave GL as the ImGui backend expects it: restore the binding, and use tightly packed rows.
	GLint previousTexture = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
	if (_texture == 0)
		glGenTextures(1, &_texture);
	glBindTexture(GL_TEXTURE_2D, _texture);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	if (snapshot.columns != _width || kLevels != _height)
	{
		_width = snapshot.columns;
		_height = kLevels;
		// Nearest: one bin is one hard-edged column, as in the design
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, _width, _height, 0, GL_RGBA, GL_UNSIGNED_BYTE, _pixels.data());
	}
	else
	{
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, GL_RGBA, GL_UNSIGNED_BYTE, _pixels.data());
	}
	glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
}

void PersistenceTexture::Release()
{
	if (_texture != 0)
		glDeleteTextures(1, &_texture);
	_texture = 0;
	_width = 0;
	_height = 0;
	_uploaded = false;
}

} // namespace gui
