# EarthBound Vita

Standalone PlayStation Vita frontend for the Snes9x 2005 Libretro core, with a Mother 3 Vita style interface and experimental expanded EarthBound rendering. Bring your own legally obtained ROM; no ROM or saves are distributed.

## Install and save compatibility

Install earthbound-vita.vpk using VitaShell. The app is EarthBound, title ID EBWD00001, version 01.00 (release v1.0.0). Put the tested USA ROM at `ux0:data/earthbound-wide/earthbound.sfc`. Widescreen requires the tested ROM identity; other ROMs are not established as compatible. The required file is not bundled or downloaded.

The release retains the Wide Test identity and `ux0:data/earthbound-wide/` data folder, so Wide Test users keep their battery saves, states and settings when updating. Back up this folder before installation and do not delete it. Battery save: `earthbound.srm`; state files: `states/`; menu preferences: `menu-settings.dat`; diagnostics: `earthbound.log`.

The earlier standard app EBVT00001 uses `ux0:data/earthbound/` and can coexist. To migrate, close both apps, back up both folders, then copy the desired standard data files into the wide folder only if they will not overwrite newer data. Preserve earthbound.srm and its backups. Settings from the standard frontend are migrated when read; old audio-only test settings and states may be incompatible. Prefer SRAM when moving between core builds; Snes9x 2005 Plus states are not interchangeable. No automatic cross-folder save migration occurs. Mother 3 data is separate.

## Features and controls

The frontend includes themed menus, button remapping, display scale/filter controls, audio settings, configurable touch shortcuts, manual/quick states, auto-resume, fast-forward and diagnostics. Fresh settings use Onett Blue; Mother 3 and the other palettes remain selectable. Your supplied startup video, menu music and effects are packaged. Credits are available in the menu. Features exposed depend on available platform facilities, including the checkpoint worker.

- Start + Select: quick menu. Cross selects and Circle cancels inside the frontend.
- Default gameplay: Circle = SNES A; Cross = B; Triangle = X; Square = Y; L/R = L/R. D-pad moves. These can be remapped.
- L + R + Square together: widescreen toggle; release all three afterward. The recognized chord suppresses digital and analog input until released. Shoulder input held before the chord may already have reached the game.
- Display > Wide, or Square on Display: same saved widescreen switch.
- Right stick left + Square during gameplay: viewport guides.
- Controls > Touchscreen Shortcuts: configure layouts, zones and single/double actions, including Toggle Widescreen. Defaults: left double tap fast-forward, right double tap menu.
- Double taps may land anywhere in the same zone within 400 ms of first release. Each contact permits up to 48 pixels movement and 400 ms duration. Swipes, zone crossings and multiple fingers are rejected.
- Cross or Start: skip the intro. System > Startup Intro enables/disables it.

## Widescreen behavior and limits

Widescreen defaults off and remains experimental. It draws a 342x224 scene with 7:6 pixel aspect, preserving the original 256x224 center and reconstructing side scenery from EarthBound map data. It recovers sprite pieces supplied by the game but rejected before OAM transfer. It does not stretch the native view. Borders slide over 350 ms; the menu pause is excluded from animation time.

Verified field text stays in the original center with the expanded world behind it. Invalid map data or unsafe overlays can temporarily close the borders without changing the saved preference. Other scenes use a PPU replay path and can show repeated tiles or incomplete effects. Actors that EarthBound has not activated can still pop into view. This release does not activate their gameplay scripts earlier. See vita-snes/HOST-OVERDRAW.md for implementation and reproduction details.

The owner reported many earlier widescreen issues fixed on Vita and earlier builds around 60 FPS. This release's LiveArea, media and latest control/transition changes have build and host validation; no physical Vita verification of this exact release is claimed. Sound accuracy is limited by Snes9x 2005. More accurate cores were investigated but are not included in this release.

## Rebuild

Install VitaSDK with its normal packages, CMake, Ninja, Make, Python 3 and FFmpeg with libx264. The SDK must include zlib, libpng, libjpeg and FreeType needed by libvita2d. Set VITASDK to its installed location, then run:

```sh
export VITASDK=/path/to/vitasdk
bash vita-snes/build-release.sh
```

Output: `build-earthbound-release/earthbound-vita.vpk`. No ROM is needed to build. The pinned Snes9x and libvita2d sources are bundled in third-party with REVISION files; the build copies and patches only a disposable core. User-owned source media is in release-assets/source and is converted by prepare_media.sh to 48 kHz stereo signed PCM and H.264/AAC MP4. See vita-snes/MEDIA.md. LiveArea artwork in assets/sce_sys already has the required dimensions and is packaged directly.

Host frontend checks: `EB_WIDE_TEST=1 python3 vita-snes/test_adapted_menu.py`, and the same command without the environment variable for standard settings migration. This requires host C++, zlib and sanitizer support. The gesture/slide checks compile vita-snes/interaction_test.cpp with -DEARTHBOUND_WIDE_EXPERIMENT and include paths vita-snes and gpsp-native. The in-game chord test is vita-snes/test_wide_shortcut.py. Host render scenarios additionally require your private ROM; do not commit their fixtures or outputs.

## Credits and licenses

See CREDITS.md, vita-snes/CREDITS.md, COPYING and dependency license files. The frontend and extension use GPL-2.0-only. Snes9x retains its own license and noncommercial distribution conditions; this is not an all-GPL project. libvita2d is MIT; fonts retain OFL/DejaVu notices. CoilSnake provided map-format references, not incorporated source. Special Thanks: deebs and in_fires.
