// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "Colormap.hpp"
#include "rf/PersistenceHistogram.hpp"
#include <cstdint>
#include <imgui.h>
#include <vector>

namespace gui
{

// The persistence histogram as an OpenGL texture: one texel per bin and 1 dB level, coloured by how often the bin
// reached that level, transparent where it never did. Texel rows run from PersistenceHistogram::kTopLevelDbfs
// downwards, so the view can place and clip it on the dBm axis with plain UV coordinates; changing the dBFS offset
// or resizing the window never rebuilds it.
class PersistenceTexture
{
public:
	PersistenceTexture() = default;
	// Doesn't free the GL texture: by destruction time the GL context may be gone. Call Release() first.
	~PersistenceTexture() = default;

	PersistenceTexture(const PersistenceTexture&) = delete;
	PersistenceTexture& operator=(const PersistenceTexture&) = delete;

	// Re-colours and uploads the texture when the snapshot or the colour map changed since the last call
	void Update(const rf::PersistenceSnapshot& snapshot, Colormap colormap);

	[[nodiscard]] bool IsEmpty() const noexcept { return _texture == 0 || _width == 0; }
	[[nodiscard]] ImTextureID Id() const noexcept { return static_cast<ImTextureID>(_texture); }

	// Frees the GL texture. Needs the GL context current.
	void Release();

private:
	// Fills _pixels from the histogram counts
	void Colorize(const rf::PersistenceSnapshot& snapshot, Colormap colormap);

	unsigned int _texture{0};
	int _width{0};
	int _height{0};
	// What the texture currently shows
	uint64_t _generation{0};
	Colormap _colormap{Colormap::Violet};
	bool _uploaded{false};
	// Row-major RGBA, rows = levels
	std::vector<ImU32> _pixels;
};

} // namespace gui
