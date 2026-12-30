# Historical test-build notes

The following records earlier test builds. Use the release README for current paths, controls and packaged features.

# EarthBound Vita frontend test 00.03

This incremental test uses Snes9x 2005 and keeps title ID `EBVT00001` and
`ux0:data/earthbound/`. It installs over the 00.02 EarthBound app, so first
back up `ux0:data/earthbound/` and keep the 00.02 VPK for rollback. It does
not alter Mother 3. The ROM and saves are not included. See [FEATURES.md](FEATURES.md)
for the reference frontend inventory, implemented features and omissions.

## Build and install

In WSL install VitaSDK and the libvita2d dependencies (zlib, libpng, libjpeg,
FreeType), CMake, Ninja, Git, Make and Python. Set `VITASDK` when it is not
`/home/halwa/vitasdk`. Run `bash vita-snes/build-frontend.sh` from the root;
the output is `build-earthbound/earthbound-frontend-test.vpk`. Snes9x source
is pinned as described in [emulator/README.md](../emulator/README.md); a
missing checkout is cloned into ignored `audit-src/`. The previous 00.02 VPK
remains at `build-snes/earthbound-test.vpk` and can be rebuilt using
`bash vita-snes/build.sh`.

Install with VitaShell, and put your own uncompressed ROM at
`ux0:data/earthbound/earthbound.sfc`. Existing battery save remains
`ux0:data/earthbound/earthbound.srm`. An unreadable or malformed existing SRAM
stops startup rather than overwriting it. The log is
`ux0:data/earthbound/earthbound.log`; fallback write errors are attempted at
`ux0:data/earthbound-log-error.txt`.

## Controls and features

Start+Select opens/closes the paused menu. A single Start or Select is delayed
up to three core frames to distinguish the chord; short presses still produce a
pulse, and longer presses remain held. Default SNES buttons are Cross=B,
Square=Y, Circle=A, Triangle=X, D-pad=D-pad, L/R=L/R, Start and Select as
named. The left stick also maps to the D-pad by default. In the menu, D-pad
navigates, Cross selects, Circle goes back, and Left/Right adjust values.
Confirmations start on Cancel. In button mapping, release the confirm button
then press a physical button; assignments swap if already used. Start+Select
cancels capture. Menu controls remain physical regardless of remapping.

Double-tap the right front touch region to open the menu and the left region
to toggle fast-forward. The quick menu also starts fast-forward, including when touch is disabled. Reopening the menu returns to normal speed. Double taps must be close together in position and
time. In menus, tap a row. Touch can be disabled under Controls. Fast-forward
targets 2x-5x, mutes game audio, and presents fewer frames; it does not skip
SNES core rendering and speed depends on the device and scene. Audio is
reopened after pausing and fast-forward. Display supports 4:3 fit, raw integer
pixel scaling and stretch, with nearest or linear filtering. No SNES gameplay
widescreen is implemented.

Five manual slots live in `ux0:data/earthbound/states/`. Loading requires a
matching ROM SHA-256, pinned core revision, serialization size and checksum;
current battery SRAM is preserved. A failed or mismatched file is not loaded.
Backups are retained when replacing files. Auto-resume defaults off; when
turned on, it attempts to load the clean-exit checkpoint and writes one only
when using the menu Exit action. Incompatible existing auto checkpoints are
not overwritten. It is not a timed autosave or suspend checkpoint. Keep
independent in-game SRAM backups: state and lifecycle behavior have not yet
been verified on Vita hardware.

The old 2005 and Plus comparison documentation follows for reference.

# EarthBound Vita comparison builds

Two independent test apps are available:

| Core | VPK | Title ID | ROM, saves and log |
| --- | --- | --- | --- |
| Snes9x 2005 | `build-snes/earthbound-test.vpk` | `EBVT00001` | `ux0:data/earthbound/` |
| Snes9x 2005 Plus | `build-snes-plus/earthbound-plus-test.vpk` | `EBVP00001` | `ux0:data/earthbound-plus/` |

The Plus build uses `USE_BLARGG_APU=1` from the same Snes9x 2005 revision. Install both apps and place a separate copy of your own ROM at `earthbound.sfc` in each directory. The Plus app reads and writes only its own `earthbound.srm` and `.bak`; it does not load or update the standard app's saves. Begin with fresh saves for the same name-entry sequence. To compare a particular existing save, back it up and copy it manually into the Plus directory while neither app is running; subsequent changes remain independent. Log fallback is `ux0:data/earthbound-plus-log-error.txt` for Plus. Both test apps use the same frontend audio buffering and controls. Test at the same volume and compare opening a fresh game, changing the window color, moving the naming cursor and confirming characters. Record the logs after at least one minute; verify Plus maintains speed and that both apps can save/relaunch before relying on either.

Build the Plus version with `bash vita-snes/build-plus.sh` after installing/building the VitaSDK and pinned libvita2d as described below. It uses a separate core build directory so it does not rebuild or replace the 2005 VPK. Neither ROM nor save is included. Preserve emulator source and its notices if redistributing; no release is made by the script.

The remainder describes the 2005 00.02 frontend, which the Plus test shares except for its isolated paths and core. The two cores each reported 59.922743 FPS, 32040 Hz signed 16-bit stereo, RGB565 and 8192-byte SRAM for the local ROM in host tests; verify the Plus device log as well.

## Existing 2005 test

Experimental standalone Snes9x 2005 Libretro frontend, based on the Vita video and audio patterns from gpsp-native. Snes9x 2005 revision: a79dfe9047e7fec58808aefe48ad2bf499c7af11. Its copyright and license notices are in `emulator/snes9x2005/copyright` and the VPK; libvita2d and frontend notices are included too. Preserve the core source and its notices when distributing builds; review its upstream terms.

Build in WSL with VitaSDK, CMake, Ninja, make, Git and VitaSDK's libvita2d dependencies (zlib, libpng, libjpeg, FreeType). Set VITASDK if needed, then run `bash vita-snes/build.sh`. The build uses the existing local Snes9x checkout and fetches the pinned libvita2d used by gpsp-native if absent. The VPK is `build-snes/earthbound-test.vpk`. Neither the ROM nor SRAM is packaged.

Install the test VPK, copy your own uncompressed SNES ROM to `ux0:data/earthbound/earthbound.sfc`, and launch. The separate title ID is `EBVT00001`. SRAM is stored as `ux0:data/earthbound/earthbound.srm`, with a backup. The core writes SRAM every five seconds and on Select+Start exit. Wait at least five seconds after saving in-game before closing via the PS button. A malformed existing SRAM file disables saving for that session; inspect `ux0:data/earthbound/earthbound.log`.

This test runs emulation from the SNES core clock and disables libvita2d vblank waiting. Watch for visual judder or tearing as well as audio changes. A 32,040 Hz core stream is resampled to 48,000 Hz stereo; prebuffer is 3,072 output frames, with an 8,192-frame queue. Audio and frame statistics are appended to `ux0:data/earthbound/earthbound.log` at startup and every five seconds, and on Select+Start exit. If the log cannot be opened or written, the app attempts `ux0:data/earthbound-log-error.txt`; if storage is unavailable both may fail. Periodic writes are closed, but sudden power loss or an OS kill can still lose the latest record. Logs persist across launches. `input_frames` and `batch_frames` count SNES stereo frames; `resampled_frames`, `consumed_frames`, `submitted_frames`, `silence_frames` and `dropped_frames` count 48 kHz stereo frames. `submitted_frames` includes silence; `consumed_frames` counts PCM removed from the queue, not proof that it was played by the hardware. The final fade/drain is not included in submitted_frames. `correction_ppm` changes the resampling ratio, and `queue_min/max` cover each logging interval. `slow_frames` counts emulation iterations taking over 1.5 times the core frame period; `longest_frame_us` and counters are cumulative.

D-pad maps to SNES D-pad; Cross=B, Circle=A, Square=Y, Triangle=X, L/R=L/R, Start and Select map directly. Select+Start exits. This audio test has no menus or save states and needs Vita verification. Keep backups of valuable saves.


## Host checks and core comparison

Run `g++ -std=c++17 -O2 -pthread vita-snes/audio_test.cpp -o build-snes-host/snes_audio_test && build-snes-host/snes_audio_test` on a host after creating `build-snes-host/`. To compare cores, build the local Snes9x 2005 Libretro core for your host and a current Snes9x Libretro core, then run `python3 vita-snes/compare_cores.py /path/to/core.so '/path/to/your/earthbound.sfc' label` for each. Run from the repository root with `build-snes-host/` present. The script uses fresh core RAM, runs 3,601 frames, presses Start on frames 900?905, then A on frames 1200?1205 and every 300 frames through 3305, and records audio statistics for frames 3000?3599. It writes private diagnostic screenshots into the ignored host build directory. Inspect them to confirm both cores reached the same name screen. The raw streams use their respective core rates and are not time-aligned; different hashes or levels do not prove which core is more accurate. The comparison does not write the ROM or SRAM into the VPK.


## Reproducing the menu and audio comparison

`scenario_compare.py` runs fresh game RAM through Start, new game, text/sound setup, moves down once in the window-color menu at frame 2400, confirms, opens the name keyboard, then moves right at frame 3300 and confirms at 3340. Use `oldscenario`, `plusscenario`, and `refscenario` labels. Repeat with `oldcontrol`, `pluscontrol`, and `refcontrol`: control runs omit only the final cursor movement and selection. The script writes screenshots and raw callback PCM to `build-snes-host/`, which is Git-ignored. These private files contain user-ROM-derived material and should not be included in releases. Pass a host core shared library and your own ROM as in the earlier example.

Build `g++ -std=c++17 -O2 vita-snes/effect_compare.cpp -o build-snes-host/effect_compare`. Pass the six `*-name.pcm` files in the order old scenario, old control, Plus scenario, Plus control, reference scenario, reference control. It subtracts each core's control and calculates a coarse lag-aligned correlation and RMS ratio with the reference, first at core output, then through the actual frontend resampler at nominal rate. This is a limited numerical comparison, not a listening test, and does not model Vita buffer scheduling, drift correction, underruns or hardware audio.

The local comparison used Snes9x 2005/Plus revision `a79dfe9047e7fec58808aefe48ad2bf499c7af11`, current Snes9x reference `af870e0e46e02c64818d02db221040cc06d4aafc`, and Snes9x 2010 `3e4f1df35ab0502192b126633091a1ddad33bd87`. For the scripted down press on frame 2400, one sampled window-interior pixel changed on frame 2418 in 2005 and Plus and frame 2419 in the two newer host cores. This measures one selected visual change, not the full transition or Vita input latency. In a limited background-subtracted, lag-aligned mono residual test around cursor/letter inputs, correlations with current Snes9x were approximately 0.21 for 2005 and 0.58 for Plus at core output, and 0.22 and 0.58 after nominal frontend resampling. Snes9x 2010 yielded approximately 0.30 in the same test. These scores are not perceptual quality or hardware-speed measurements; timing, mixing and differences in the reference affect them.

## Host verification

From WSL, run `g++ -std=c++17 -O2 vita-snes/frontend_logic_test.cpp -lz -o
build-snes-host/frontend_logic_test && build-snes-host/frontend_logic_test`,
then compile and run `vita-snes/atomic_storage_test.cpp` similarly (without
`-lz`) and `vita-snes/audio_test.cpp`. Create `build-snes-host/` first if
needed. `state_roundtrip_test.py save /path/to/core.so /path/to/rom.sfc` and
then the same command with `load` run the pinned host 2005 core in separate
processes; compare the printed frame hashes. The test writes a private raw
state only under ignored `build-snes-host/`. It does not write the ROM into a
package or replace Vita save files.
