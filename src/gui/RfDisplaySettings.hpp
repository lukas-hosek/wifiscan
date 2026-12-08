// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "Colormap.hpp"

namespace gui
{

// How Spectrum+RF draws measured RF. Display only: changing it never touches the device or clears the persistence.
struct RfDisplaySettings
{
	Colormap colormap{Colormap::Violet};
	// HackRF power isn't calibrated, so RF has its own dBFS scale: dBFS = dBm + offset on the shared grid. Moving it
	// slides the RF picture against the APs' dBm scale.
	int dbfsOffsetDb{-10};
};

} // namespace gui
