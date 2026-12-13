# wifiscan

A small Linux ImGui & terminal app that scans for nearby WiFi networks and displays them in a spectrum & list view.
Optional  [HackRF](https://greatscottgadgets.com/hackrf/) support for real-time spectrum view.

<img src="docs/spectrum.png" alt="The GUI's Spectrum view: the access points on 2.4 GHz above the network list">

<img src="docs/spectrum-rf.png" alt="The GUI's Spectrum+RF mode on 5 GHz: the HackRF's persistence heat map behind the access points, with the settings popover open">

<img src="docs/lanes.png" alt="The GUI's Lanes view: each access point as a bar across its channels, stacked in lanes under the per-channel AP counts">

<img src="docs/tui.png" alt="The terminal UI: the access points as bars above the network list">


## How to use:

```bash
# Running as an unpriviledged user will show just the networks that are on the same channel.
# To be able to scan channels, the program needs to have `CAP_NET_ADMIN` / root permissions:
sudo wifiscan

# By default the program uses the first wifi interface. To specify an interface explicitly:
sudo wifiscan wlan0

# Force-run in terminal UI:
sudo wifiscan --tui

# Non-interactive mode performs a single scan and dumps the network list to a terminal:
sudo wifiscan --non-interactive
```

## HackRF

Wifiscan can be optionally built with HackRF support. With a HackRF plugged in, the GUI's **Spectrum+RF** mode draws a persistence heat map of the received power behind the access points.

- The HackRF needs firmware 2023.01.1 or newer for sweep mode. Check it with `hackrf_info` (`sudo apt install hackrf`), update it with `hackrf_spiflash -w hackrf_one_usb.bin` from a [HackRF release](https://github.com/greatscottgadgets/hackrf/releases).
- The device is opened only while Spectrum+RF is shown, so other programs can use it the rest of the time.
- Without root, your user needs access to the USB device: the udev rules installed with libhackrf give it to the `plugdev` group.

## Requirements

- GCC 12+ (C++20)
- CMake 3.22+
- libnl: `sudo apt install libnl-3-dev libnl-genl-3-dev`
- Root / `CAP_NET_ADMIN` to read scan results
- For the ImGui mode (built by default): GLFW + OpenGL — `sudo apt install libglfw3-dev`. Disable with `-DWIFISCAN_ENABLE_GUI=OFF` for a terminal-only build with no graphics dependencies.
- For HackRF support (built by default with the GUI): libhackrf — `sudo apt install libhackrf-dev`. Disable with `-DWIFISCAN_ENABLE_RF=OFF` to build without it.

## Install

```bash
# Clone with submodules (includes FTXUI, fmt, ImGui and PocketFFT)
git clone --recurse-submodules https://github.com/lukas-hosek/wifiscan.git
cd wifiscan

# Build (Release) and install to /usr/local/bin
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
sudo cmake --install build
```

Optional parts are switched off at configure time:

```bash
# GUI without HackRF support (no libhackrf needed)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DWIFISCAN_ENABLE_RF=OFF

# Terminal only: no GUI and no HackRF (no GLFW, OpenGL or libhackrf needed)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DWIFISCAN_ENABLE_GUI=OFF
```

## Development build

```bash
# If you already cloned without --recurse-submodules
git submodule update --init --recursive

# Configure optimised, with debug symbols and compile commands for tooling
# (at -O0 the HackRF FFTs alone take most of a core)
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

# Build
cmake --build build -j$(nproc)

# Run directly from the build directory
sudo ./build/wifiscan
```

## License

MIT — see [LICENSE](LICENSE).

The GUI's bevelled controls come from [imgui-bevel](https://github.com/lukas-hosek/imgui-bevel) (MIT), kept in [third_party/imgui-bevel](third_party/imgui-bevel) and developed here.

The GUI embeds [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) Regular, SemiBold and Italic, which come with imgui-bevel and are licensed under the SIL Open Font License 1.1: see [third_party/imgui-bevel/fonts/JetBrainsMono](third_party/imgui-bevel/fonts/JetBrainsMono/OFL.txt).

