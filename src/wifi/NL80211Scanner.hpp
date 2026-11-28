// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "IScanner.hpp"
#include <stdexcept>

struct nl_sock;
struct nl_msg;
struct nl_cb;
struct sockaddr_nl;
struct nlmsgerr;

namespace wifi
{

class ScanError final : public std::runtime_error
{
	using std::runtime_error::runtime_error;
};

class NL80211Scanner final : public IScanner
{
public:
	// Auto-detects the first wireless interface via /sys/class/net/*/wireless
	NL80211Scanner();

	// Binds the scanner to a specific interface name (e.g. "wlp3s0")
	explicit NL80211Scanner(std::string ifaceName);

	~NL80211Scanner() override;

	NL80211Scanner(const NL80211Scanner&) = delete;
	NL80211Scanner& operator=(const NL80211Scanner&) = delete;

	[[nodiscard]] std::vector<Network> GetNetworks() override;
	bool TriggerScan(std::stop_token stopToken) override;
	[[nodiscard]] const std::string& GetInterface() const noexcept override { return _iface; }
	[[nodiscard]] const std::string& GetLastError() const noexcept override { return _lastError; }

private:
	void InitNl();
	void CleanupNl() noexcept;

	// Parses one BSS netlink message and appends the decoded Network to
	// _pendingScanResults. Called by the static trampoline
	// NlBssMessageCallback.
	[[nodiscard]] int ProcessBssMessage(nl_msg* message);

	// Parses multicast scan-event messages; sets _scanDone or _scanAborted.
	// Called by the static trampoline NlScanEventCallback.
	[[nodiscard]] int ProcessScanEvent(nl_msg* message);

	// Stores the error description from a failed netlink operation into
	// _lastError. Called by the static trampoline NlErrorCallback.
	void StoreNlError(nlmsgerr* error);

	// Static trampolines required by the libnl C API (void* is always this
	// instance). Each one casts to NL80211Scanner* and forwards to the typed
	// instance method above.
	[[nodiscard]] static int NlBssMessageCallback(nl_msg* message, void* scannerInstance);
	[[nodiscard]] static int NlDumpFinishedCallback(nl_msg* message, void* scannerInstance);
	[[nodiscard]] static int NlErrorCallback(sockaddr_nl* sourceAddress, nlmsgerr* error, void* scannerInstance);
	[[nodiscard]] static int NlTriggerAckCallback(nl_msg* message, void* scannerInstance);
	[[nodiscard]] static int NlTriggerErrorCallback(sockaddr_nl* sourceAddress, nlmsgerr* error, void* scannerInstance);
	[[nodiscard]] static int NlScanEventCallback(nl_msg* message, void* scannerInstance);

	// Wireless interface name (e.g. "wlp3s0")
	std::string _iface;

	// Kernel interface index corresponding to _iface
	int _ifindex{0};

	// Netlink socket used for all nl80211 communication
	nl_sock* _sock{nullptr};

	// Generic netlink family ID for nl80211, resolved once during InitNl()
	int _nl80211Id{-1};

	// Collects decoded Network entries during a single GetNetworks() call;
	// cleared at the start of each call and moved into the return value when
	// done
	std::vector<Network> _pendingScanResults;

	// Human-readable description of the most recent error, empty if none
	std::string _lastError;

	// Transient flags used only during a single TriggerScan() call
	bool _scanDone{false};
	bool _scanAborted{false};
	bool _triggerAcked{false};
	int _triggerErrno{0};
};

// Enumerates wireless interface names by checking
// /sys/class/net/<name>/wireless
[[nodiscard]] std::vector<std::string> FindWirelessInterfaces();

} // namespace wifi
