# Secret of Evermore SNES Recomp (Linux)

A native Linux x86-64 build of **Secret of Evermore** (USA), made with the
[snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) static
recompilation framework. The game code currently runs through snesrecomp's
low-level (interpreted) tier; only the entry points are listed in
`recomp/symbols.toml`.

## Your ROM

You must legally own the game. No ROM is included. Put your dump in this folder
as `Secret of Evermore (USA).sfc` (no copier header).

| Property | Value |
| :--- | :--- |
| Region | USA |
| Mapping | HiROM, 3 MiB |
| CRC32 | `a5c0045e` |
| SHA-256 | `17c864a76d498feb6479eee8e7d6807b951c66225033228622bb66754baab1db` |

## Build

Needs git, a C/C++ compiler, CMake 3.20+, Rust (cargo) and Python 3.11+, plus
the OpenGL, X11/Wayland, audio and FreeType development packages.
On Ubuntu 24.04:

```bash
sudo apt install build-essential git cmake python3 cargo-1.89 rustc-1.89 \
  libgl-dev libegl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev \
  libxi-dev libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev \
  libwayland-dev wayland-protocols libdecor-0-dev libasound2-dev libpulse-dev \
  libpipewire-0.3-dev libudev-dev libdbus-1-dev libdrm-dev libgbm-dev \
  libfreetype-dev libharfbuzz-dev
export PATH=/usr/lib/rust-1.89/bin:$PATH
./build.sh
```

The first build needs internet access: it downloads the two framework
repositories and, if your system has no SDL3 package, the SDL3 source.

## Play

Run `./launcher.sh`. Choose the screen mode there and press PLAY; the choices
are saved to `build/config.ini`. The 16:9 and 16:10 modes use the HD-2D shader
from the assets folder (choosing CRT scanlines uses that shader instead).
Integer scaling shows whole-number pixel sizes, with black borders around.

## Known issues

- Widescreen (16:9 and 16:10) takes the side tiles from the game's own map
  (see `WIDESCREEN.md`). 16:9 was checked through the intro only; 16:10 and
  later areas are untested. Narrow rooms have black bars.
- Widescreen has not been checked with sprites entering from the sides.
- The launcher's refresh rate and colour options are not saved.
- Audio and physical gamepads are untested.

## Controls

| Action | Key |
| :--- | :--- |
| Move | Arrow keys |
| Attack / Confirm (B) | Z |
| Run / Cancel (A) | X |
| Ring Menu (Y) | A |
| Dog Switch (X) | S |
| L / R | C / V |
| Start / Select | Enter / Right Shift |
| Fullscreen | Alt+Enter |
| Rewind | F12 |
| Quick save / load | Shift+F1..F10 / F1..F10 |
| Fast-forward | Tab |
| Pause | P |
| Performance overlay | F |
| Quit | Esc |

Gamepads supported by SDL3 are detected automatically.

## Credits & License

Built with snesrecomp by RetroPortingToolKit. See `LICENSE`.
Original game © 1995 Square Co., Ltd.
