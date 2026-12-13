---
name: gui-test
description: Launch wifiscan's GUI on the X display, drive it with keys and clicks, and take screenshots to check a change visually, including the HackRF Spectrum+RF mode and its settings popover. Use when asked to check, test, run or screenshot the GUI.
---

# Testing the wifiscan GUI

`gui.py` (next to this file) does all of it with python-xlib and PIL. The session is Cinnamon on X11, `:0`, one 3840×2160 screen. Don't use `xwd` or `gnome-screenshot`. xwd's pixels on this X server come out grey and striped when converted naively, and gnome-screenshot fails.

```sh
G=.claude/skills/gui-test/gui.py
cmake --build build -j$(nproc)
python3 $G start                  # launches build/wifiscan --gui, waits for its window
python3 $G key m                  # mode: Spectrum -> Spectrum+RF -> Lanes
python3 $G key Tab                # band: 2.4 -> 5 -> 6 GHz
python3 $G shot <scratchpad>/a.png            # the whole window, 1:1 pixels
python3 $G shot <scratchpad>/z.png 2600 0 1240 900   # window-relative crop x y w h, to read small text
python3 $G click X Y              # window-relative, the same pixels as a full shot
python3 $G drag X1 Y1 X2 Y2
python3 $G wait 8                 # let the persistence fill
python3 $G stop                   # q, then waits until it exits and the HackRF is free
```

## Rules
- **The user's own wifiscan.** If `start` says wifiscan already runs, that instance is the user's, and it holds the HackRF. Ask them to close it. Never kill it, and don't click in it.
- **Screenshots go in the session scratchpad.** Give the user their full paths.
- **`shot` captures only the wifiscan window** and raises it first. Never grab the whole screen: the other windows are the user's private business.
- Keys and clicks activate the window first, so they never land in another app.
- The app is unprivileged here, so the network list shows only the kernel's cached results. The user verifies scanning with `sudo`.
- **Let the persistence fill.** After switching band or settings, run `gui.py wait SECONDS` before the shot. The default history is 500 sweeps: about 6 s on 2.4 GHz, about 45 s on 5 GHz.

## The settings popover (Spectrum+RF)
- Open it by clicking the cog, the round button left of the Spectrum / Spectrum+RF / Lanes toggle, top right. Find its position in a full shot.
- Close it with `key Escape`.
- Rows from the top:
  - RF amp (checkbox), LNA gain, VGA gain, Baseband filter (combo), Antenna power. **Never switch Antenna power on**: it puts 3.3 V on the antenna port.
  - Dwell per step (slider), Bin width (combo).
  - History (slider), the dBFS offset.
  - Footer: sweep rate, and a Defaults button.
- **Sliders** move in stops. A click on the track jumps the grab there, so click at `left + (right − left) · stop / (stops − 1)`. Here `left` and `right` are the track's ends inset by half the grab width (5 px × DPI scale). Then crop-shot the row to read the value, and nudge by a few px if it landed one stop off.
  - LNA: 0–40 dB in 8 dB steps (6 stops).
  - VGA: 0–62 dB in 2 dB steps (32 stops).
  - History: 50–2000 sweeps in steps of 50 (40 stops).
- **Combos:** click to open, shot to find the item, click it.
- Settings are per band and are not saved: every launch starts at the defaults.

## The imgui-bevel demo
The library's demo has its own skill, with its own script: `third_party/imgui-bevel/.claude/skills/gui-test`.

## Presets
| Band | Settings | What to expect |
|---|---|---|
| 2.4 GHz | defaults (amp off, LNA 32, VGA 20, 455 kHz bins) | Continuous floor; arcs about 22 MHz wide from DSSS beacons above it |
| 5 GHz | **RF amp on, LNA 32, VGA 28**; the rest default | At the defaults only the floor shows. With this gain, a nearby 160 MHz AP on channels 36–64 stands above the floor |
| 6 GHz | defaults | Flat floor |

## Known non-bugs
Don't re-investigate these:
- **Narrow carriers near 5185 MHz and 6690 MHz:** HackRF mixer spurs. They move when the sweep's tuning grid moves.
- **Constant carrier at 2439–2440 MHz:** a real signal in the room.
- **Floor brightness:** the floor is a thick band reaching down to about −100 dBFS. Every FFT is one hit, and the colour scale is logarithmic, so rare low readings show too.
