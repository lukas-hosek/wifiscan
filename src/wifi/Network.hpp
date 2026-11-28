// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace wifi
{

enum class Band
{
	GHz2_4,
	GHz5,
	GHz6,
	Unknown
};

// Detected 802.11 PHY generation. Mapped from which capability IEs the AP
// advertises.
enum class WifiStandard
{
	Unknown,
	A,
	B,
	G,
	N,
	AC,
	AX,
	BE
};

// Detected link-layer security. Derived from the RSN IE, vendor WPA IE and the
// Privacy bit in the BSS Capability info field.
enum class Security
{
	Unknown,
	Open,
	WEP,
	WPA,				  // WPA1 (vendor IE, Microsoft OUI type 1)
	WPA2_Personal,		  // RSN with PSK AKM
	WPA2_Enterprise,	  // RSN with 802.1X AKM
	WPA3_SAE,			  // RSN with SAE AKM
	WPA2_WPA3_Transition, // RSN with both PSK and SAE
	OWE					  // Opportunistic Wireless Encryption
};

struct Network
{
	// Human-readable network name; empty string if the AP broadcasts a hidden
	// SSID
	std::string _ssid;

	// MAC address of the access point formatted as "AA:BB:CC:DD:EE:FF"
	std::string _bssid;

	// Center frequency of the primary 20 MHz channel in MHz (e.g. 2412 for 2.4 GHz channel 1)
	uint32_t _frequency;

	// Received signal strength in dBm; converted from kernel mBm value (divided
	// by 100)
	int32_t _signalDbm;

	// 802.11 channel number of the primary channel, derived from _frequency
	int _channel;

	Band _band;

	// Edges of the whole operating channel in MHz (centre +- width / 2). For 80+80 MHz only the 80 MHz segment that
	// holds the primary channel. 0 when the frequency is unknown.
	uint32_t _frequencyLow{0};
	uint32_t _frequencyHigh{0};

	// Lowest and highest channel of the band whose centre lies within [_frequencyLow, _frequencyHigh], edges
	// included. On 2.4 GHz this includes the neighbours the signal bleeds into (20 MHz on channel 6 gives 4..8), so
	// overlapping ranges mean interfering networks. On 5/6 GHz it is exactly the network's own 20 MHz channels.
	int _channelLow{0};
	int _channelHigh{0};

	// True when the kernel reports NL80211_BSS_STATUS_ASSOCIATED for this BSS
	bool _connected;

	// Operating channel width in MHz: 20, 40, 80, 160, 320 (80+80 counts as 160). 0 means unknown.
	uint16_t _widthMhz{0};

	// Detected 802.11 PHY generation
	WifiStandard _standard{WifiStandard::Unknown};

	// Detected link-layer security
	Security _security{Security::Unknown};

	// Theoretical max PHY rate in Mbps for a single link (peak MCS × streams ×
	// width). 0 when we lack enough information to estimate.
	uint32_t _maxRateMbps{0};

	// BSS Load IE — number of associated stations. -1 means the AP didn't
	// advertise it.
	int16_t _stationCount{-1};

	// BSS Load IE — channel utilisation byte (0-255, 255 = fully busy). -1 if
	// absent.
	int16_t _channelUtilization{-1};

	// Number of spatial streams (1-8) inferred from the HT/VHT MCS bitmaps. 0 =
	// unknown.
	uint8_t _spatialStreams{0};

	// Returns signal quality mapped linearly from [-100, -30] dBm to [0, 100]
	[[nodiscard]] int SignalQuality() const noexcept;

	// The SSID, or "(hidden)" when the AP doesn't broadcast one. Views into _ssid, so it lives as long as this.
	[[nodiscard]] std::string_view DisplaySsid() const noexcept;
};

[[nodiscard]] int FreqToChannel(uint32_t frequencyMhz) noexcept;
// Centre frequency of a channel of the band in MHz; 0 for Band::Unknown
[[nodiscard]] uint32_t ChannelToFreq(int channel, Band band) noexcept;
[[nodiscard]] Band FreqToBand(uint32_t frequencyMhz) noexcept;
[[nodiscard]] std::string BandLabel(Band band);

// Short label for the table column (e.g. "ax", "ac", "n", "-").
[[nodiscard]] std::string StandardLabel(WifiStandard standard);

// Short label for the security column (e.g. "WPA3", "WPA2", "WPA2/3", "Open").
[[nodiscard]] std::string SecurityLabel(Security security);

} // namespace wifi
