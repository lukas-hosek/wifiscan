# wifiscan

Linux WiFi scanner in C++20. It scans through nl80211 (libnl) and has three front-ends: an ImGui GUI, an FTXUI TUI and a non-interactive dump. The GUI can also sweep the band with a HackRF (libhackrf) and show raw RF power in its Spectrum+RF mode.

## Build
- Build system: CMake. Build dir is `build/`
- Build: `cmake --build build -j$(nproc)`
- `CMakeLists.txt` lists sources explicitly. Add new .cpp files by hand; GUI files go in the `if(WIFISCAN_ENABLE_GUI)` block (code guarded by `#ifdef WIFISCAN_GUI`)
- HackRF support is optional: `-DWIFISCAN_ENABLE_RF=OFF` builds without libhackrf, `src/rf/` or the Spectrum+RF mode. RF needs the GUI and is switched off with it. RF files (all of `src/rf/` and the GUI's RF files) go in the `if(WIFISCAN_ENABLE_RF)` block; code elsewhere that uses them is guarded by `#ifdef WIFISCAN_RF`
- PocketFFT (header-only) is a git submodule in `third_party/pocketfft`
- imgui-bevel is a git subtree in `third_party/imgui-bevel`, not a submodule. Its own `CMakeLists.txt` lists its sources
- There are no tests

## Run
- `./build/wifiscan [iface] [--gui|--tui|--non-interactive]`
- With no flag it starts the GUI if `$DISPLAY` or `$WAYLAND_DISPLAY` is set, otherwise the TUI
- Triggering scans needs root or CAP_NET_ADMIN. Unprivileged, GUI/TUI show only the kernel's cached results (current channel); `--non-interactive` exits with `Trigger scan failed (1)` (EPERM)
- The agent shell has no sudo and no real terminal (the TUI needs the alternate screen). It can open the GUI unprivileged on the X display (`:0`) for a visual check, and it can reach the HackRF. The user does runtime verification with `sudo ./build/wifiscan`
- HackRF sweep mode needs firmware with USB API 1.04 or newer (release 2023.01.1+). With older firmware the GUI shows a "too old" error instead of sweeping

## Layout
- `src/main.cpp`: argument parsing and UI selection
- `src/wifi/`: `IScanner` interface, `NL80211Scanner` (libnl), `Network` model, IE parsing (`IE.hpp`), `ChannelPlan` (per-band channel lists and slot geometry)
- A network's channel extent (`_frequencyLow/High`, `_channelLow/High`) is derived once in the scanner from the HT/VHT/HE/EHT Operation IEs; frontends only draw it
- `src/tui/`: FTXUI `App` plus panels (`IPanel`: Spectrum, NetworkTable, StatusBar)
- `src/gui/`: ImGui `App` plus the same panels (mirrors tui). The status bar ends in imgui-bevel's `ThemePicker`; the theme is not saved, every start opens in Navy. `Theme` (`gui::theme`) follows the current bevel theme: neutrals from its palette, the other colours (signal, warning, RF) from a dark or a light set picked by the theme's `isLight`. The Spectrum+RF plot stays dark in every theme (`theme::ScopedDarkColors`), as its colormaps need a black background. RF only: `SpectrumRfView` (persistence heat map behind the AP humps, dBFS gutter), `RfControls` (toolbar status, run toggle, settings popover), `PersistenceTexture`, `Colormap`
- `third_party/imgui-bevel/` (`namespace bevel`, see "imgui-bevel" below): the reusable bevelled controls, as a library, designed in the imgui-bevel design system (see "GUI design artifacts"). `Bevel` paints them all (keys, wells, raised popover, etched frames). On top of it: `KeyGroup` (keys in a trough), `SegmentedControl`, `PushButton`, `Checkbox`, `StopSlider`, `ComboBox`, `Popover` (with form rows and rules) and `EtchedPanel` (the main window's panes). Each control is a member object configured once and rendered every frame with the caller's state
  - `bevel::GetStyle()` holds the palette, the fonts and `cornerRadius`, the one knob for every corner radius. The default palette, `bevel::themes::Navy`, has wifiscan's colours; `gui::theme` keeps only the ones the rest of the GUI uses
  - `bevel::LoadDefaultFonts()` loads JetBrains Mono Regular, SemiBold and Italic, which `gui::fonts` uses too. wifiscan embeds no fonts of its own
- `src/rf/`: `ISpectrumScanner` interface and `ISweepSink`, `HackRfSpectrumScanner` (libhackrf sweep mode, as `hackrf_sweep` does it), `SweepAssembler` (16 KiB sweep blocks to per-tuning FFT captures on the sweep's bin grid), `Fft` (PocketFFT), `PersistenceHistogram` (hits per bin and dB level from every FFT, over the last N sweeps kept in chunks), `SweepSession`
- `src/non_interactive/`: one scan, then prints the list and exits
- `src/utils/TextUtil`
- `docs/`: the README screenshots, `spectrum.png`, `spectrum-rf.png`, `lanes.png` and `tui.png`
- App pattern: a background `std::jthread` ScanLoop fills a mutex-guarded `_networks` snapshot and the main thread renders it. The jthread member is declared last so it is destroyed first
- RF threading: the render thread only sets the desired state on `SweepSession` and copies snapshots. The session's control jthread makes every device call (open/close, start/stop, settings) by reconciling that desired state. libhackrf's USB thread feeds `SweepAssembler`, which streams each tuning's FFTs into `PersistenceHistogram`

## GUI design artifacts
- The GUI's design lives in the claude.ai Design canvas "wifiscan GUI": https://claude.ai/artifact/NqkcELVnj6mUZs4Jo9tct5 (slug `b0de7ca1-b877-4c27-be31-ac987cfcf076`)
- Its one page, "Current state", mocks up the main window (Spectrum and Lanes views) and the HackRF mode's plates (the persistence view, the settings popover open), and has the theme palette, the typography and notes on how the GUI behaves
- The UI elements are designed in a separate artifact: the claude.ai Design System "imgui-bevel", https://claude.ai/artifact/N2LaX7UvqztMoBiP9RSoWe (slug `aa3fb890-278e-4d7f-968a-ef03dbdc9d97`). It has every bevelled control in every state, both themes and the typography rules. Use it to design or change a control; the canvas shows the controls only as they sit in wifiscan's screens
- The user may ask to bring either up to date with the code, or to use them as the reference when designing the GUI for a new feature

## imgui-bevel

`imgui-bevel` is a library of UI elements with a uniform look. It is used for all UI controls of the gui mode.

- imgui-bevel is actively developed here, in `third_party/imgui-bevel` (a git subtree of github.com/lukas-hosek/imgui-bevel). Change it freely whenever wifiscan needs a new control, a fix or a new look, and commit it like any wifiscan file
- Reuse code! Whenever a new UI element is developed, and it's not a bespoke one-off type of element, add it into imgui-bevel, make it generic and prepare it for reuse.
- Keep it free of wifiscan: no wifiscan includes, names or examples. Its target can't see `src/`, so the build catches a stray include. Its files have their own header (`// imgui-bevel - copyright (c) 2026 Lukas Hosek`) and follow the same coding guidelines. Generic additions (a new control, a new theme) go there; how wifiscan uses them goes in `src/gui/`
- Navy is wifiscan's palette: after a change to Navy, the controls' metrics or the fonts, wifiscan must look the same unless the change is meant to alter it
- It has its own CLAUDE.md, `third_party/imgui-bevel/.claude/CLAUDE.md`: read it before working on the library
- `imgui-bevel` has its own demo app, built on its own in the library's build dir: `cmake -S third_party/imgui-bevel -B third_party/imgui-bevel/build && cmake --build third_party/imgui-bevel/build -j$(nproc)` gives `third_party/imgui-bevel/build/demo/imgui_bevel_demo`. The library's own gui-test skill (`third_party/imgui-bevel/.claude/skills/gui-test`) drives it
- Publish only when the user asks: `git subtree push --prefix=third_party/imgui-bevel git@github.com:lukas-hosek/imgui-bevel.git wifiscan`. Then `wifiscan` is merged into `main` in imgui-bevel, through a pull request or directly, as the user says
- Bring in changes made elsewhere: `git subtree pull --prefix=third_party/imgui-bevel git@github.com:lukas-hosek/imgui-bevel.git main`
- Never use `--squash` on this prefix: `subtree split` and `push` rely on the full history


## Coding guidelines
- Write human-readable, self-explaining code.
- Use self-explaining names for variables and classes.
- Use namespaces to separate logical parts of the program: `namespace wifi`, `namespace tui` etc.
- Use virtual interfaces where a class has, or is expected to have, more than one implementation, or where callers should depend only on the contract (e.g. `IScanner`).
- Prefer methods to free helper functions if the routine logically belongs to a class.
- Add short comments to non-trivial code sections. Explain **why, not how**
- Do not duplicate code.
- Formatting: `.clang-format` (Allman braces, tabs, 120 columns).

Every file starts with this header:
```cpp
// SPDX-License-Identifier: MIT
// wifiscan - copyright (c) 2026 Lukas Hosek
```

### Naming conventions:
- Namespaces `namespace wifi`
- Interface classes: IPascalCase `class IPanel`
- Implementation classes: PascalCase `class NetworkTablePanel : public IPanel final`
- Function variables: camelCase `int channelCount;`
- Member variables: prefixed by underscore `wifi::IScanner& _scanner;`
- Free functions, member functions and member types: PascalCase `void SetStatus(const std::string& msg);`