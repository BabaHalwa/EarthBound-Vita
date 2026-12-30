# EarthBound Vita

EarthBound Vita runs the USA version of EarthBound on PlayStation Vita using Snes9x 2005 and Libretro. It adapts the Mother 3 Vita frontend and adds optional widescreen exploration.

## Installation

1. Install `earthbound-vita.vpk` with VitaShell. Version 01.10 updates the EarthBound app with title ID `EBWD00001`.
2. Create `ux0:data/earthbound/` if needed. Place your own uncompressed USA ROM at `ux0:data/earthbound/earthbound.sfc`.
3. Launch EarthBound. The game reads an existing 8 KiB battery save from `ux0:data/earthbound/earthbound.srm` and creates a save when the game writes SRAM.

The app uses the same folder for settings (`menu-settings.dat`), save states (`states/`) and diagnostics (`earthbound.log`). Existing files in this folder work directly. If you have a save elsewhere, copy it into the canonical folder only if the destination is empty. Back up both saves before choosing between different playthroughs. Older test folders are left alone.

## Controls

| Action | Default control |
| --- | --- |
| Quick menu | Start + Select |
| Confirm or cancel in the quick menu | Cross or Circle |
| SNES A, B, X, Y | Circle, Cross, Triangle, Square |
| Move | D-pad or left stick |
| Widescreen | Press L + R + Square together and release all three |
| Widescreen in settings | Display ? Wide, or Square on Display |
| Viewport guides | Hold the right stick left and tap Square |
| Skip the intro | Cross or Start |

Use **Controls ? Touchscreen Shortcuts** to assign single or double taps, including Toggle Widescreen. By default, double tap the left half for fast-forward and the right half for the menu. The second tap can land anywhere in the same zone within 400 ms of the first release. Each tap allows up to 48 pixels of movement.

The frontend supports button remapping, 12 themes, adjustable audio, nearest and linear filtering, display scaling, five manual state slots, quick saves and auto-resume. Automatic checkpoint options depend on the storage worker starting successfully. Onett Blue is the default for new settings. Use **System ? Startup Intro** to control the bundled intro and **System ? Diagnostics** for timing logs.

## Widescreen

Wide defaults to off. The tested USA ROM supports a 342 ? 224 view with a 7:6 pixel aspect ratio. The renderer preserves the native 256 ? 224 center and builds the margins from game map data and available sprites. The 350 ms slide reveals the extra scenery.

Startup, title screens, encounters, battles and recognized scripted cameras use the original view. The sides reopen when the field is ready. The notification reports the saved setting even during a temporary override. Field menus and dialogue can stay wide.

Widescreen is experimental. Some characters appear abruptly when the game activates them. Unverified map data can close the borders temporarily. Scripts using ordinary field cameras can stay wide and expose visual errors. Snes9x 2005 can produce inaccurate sound effects. Vita speed and audio stability vary by scene.

## Build from source

Install VitaSDK with zlib, libpng, libjpeg and FreeType, plus CMake, Ninja, Make, Python 3 and FFmpeg with libx264. Set `VITASDK` to your SDK directory and run:

```sh
bash vita-snes/build-release.sh
```

The build produces `build-earthbound-release/earthbound-vita.vpk`. It uses the pinned Snes9x 2005 and libvita2d sources in `third-party/`, the LiveArea files in `assets/sce_sys/` and the media inputs in `release-assets/source/`. The build converts the intro and menu audio automatically. A ROM is needed only for play and game replays.

Run `bash run-host-checks.sh` on Linux or WSL with a C++17 compiler, zlib and sanitizer support. See [scene handling](vita-snes/PRESENTATION.md), [host replays](vita-snes/HOST-OVERDRAW.md) and [media preparation](vita-snes/MEDIA.md).

## Credits

See [credits](CREDITS.md) and [dependency versions](DEPENDENCIES.md). The frontend uses GPL-2.0-only. Snes9x has separate noncommercial terms. The package includes upstream notices for the emulator, libvita2d, zlib, SHA-256 and fonts. Special Thanks to **deebs** and **in_fires**.
