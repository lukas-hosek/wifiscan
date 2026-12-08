// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
#pragma once
#include "NetworkTablePanel.hpp"
#include "SpectrumPanel.hpp"
#include "StatusBarPanel.hpp"
#include "wifi/IScanner.hpp"
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>
#ifdef WIFISCAN_RF
#include "rf/ISpectrumScanner.hpp"
#include "rf/SweepSession.hpp"
#endif

struct GLFWwindow;

namespace gui
{

// Cheap, side-effect-free probe for whether a graphical session is available.
// Returns true when a display environment variable ($WAYLAND_DISPLAY or
// $DISPLAY) is set and non-empty. Used to auto-select the GUI when no UI flag
// was given.
[[nodiscard]] bool IsGuiSupported();

// Graphical front-end (wifiscan --gui). Mirrors tui::App: owns the background
// scan thread + shared state and runs the render loop on the main thread. Uses
// a GLFW + OpenGL3 Dear ImGui backend instead of FTXUI.
class App
{
public:
#ifdef WIFISCAN_RF
	// spectrumScanner feeds the Spectrum+RF mode
	App(wifi::IScanner& scanner, rf::ISpectrumScanner& spectrumScanner);
#else
	explicit App(wifi::IScanner& scanner);
#endif

	// Opens the window and runs the ImGui loop; blocks until the window is
	// closed or the user presses 'q' / Escape.
	void Run();

private:
	// Builds one frame's UI from the latest snapshot.
	void RenderFrame();

	// Background thread body: mirrors tui::App::ScanLoop but wakes the render
	// loop via glfwPostEmptyEvent() (thread-safe) instead of FTXUI's task
	// queue.
	void ScanLoop(std::stop_token stopToken);

	wifi::IScanner& _scanner;

	GLFWwindow* _window{nullptr};

	// Most recent scan results shared between the scan thread and the render
	// thread
	std::vector<wifi::Network> _networks;

	// Guards _networks and _statusMsg
	std::mutex _mutex;

	// Human-readable status line updated after each scan
	std::string _statusMsg{"Scanning..."};

	// BSSID of the AP selected in the table or either spectrum mode; empty when nothing is selected. Only the
	// render thread touches it, so it needs no lock.
	std::string _selectedBssid;

#ifdef WIFISCAN_RF
	// Declared before the panels, which keep a reference to it. Run() starts it once GLFW is up and stops it before
	// GLFW goes down, as its change callback wakes the GLFW event loop.
	rf::SweepSession _sweepSession;
#endif

	SpectrumPanel _spectrumPanel;
	NetworkTablePanel _networkTablePanel;
	StatusBarPanel _statusBarPanel;

	// Set when the user presses 'q' / Escape
	bool _quit{false};

	// Declared last so it is destroyed first: its destructor
	// request_stop()+join()s before the shared state it touches is torn down
	// (same invariant as tui::App).
	std::jthread _scanThread;
};

} // namespace gui
