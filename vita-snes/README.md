# EarthBound Vita themes test 00.05

This test uses Snes9x 2005 and adapts `gpsp-native/quick_menu.cpp` and its
font atlases, input, touch editor, transitions, and optional menu-audio mixer.
See [FEATURES.md](FEATURES.md) for a feature-by-feature audit, remaining
blockers, and tests. It is not yet full parity or hardware-verified.

## Install and build

1. Back up `ux0:data/earthbound/`, including `earthbound.srm` and `states/`.
2. Install `build-earthbound/earthbound-themes-test.vpk` with VitaShell. This
   updates the existing EarthBound title `EBVT00001`; it does not install over
   the Mother 3 app. Your ROM remains at
   `ux0:data/earthbound/earthbound.sfc` and SRAM remains at
   `ux0:data/earthbound/earthbound.srm`.
3. Keep `build-earthbound-rollback/earthbound-00.04.vpk` or
   `build-earthbound-rollback/earthbound-00.03.vpk` or
   `build-snes/earthbound-test.vpk` for rollback. Both use the same EarthBound
   title ID. No ROM, save, or optional menu media is included in the VPK.
   Version 00.04 cannot read 00.05's new settings format; restore your backed-up
   `menu-settings.dat` if rolling back and you want those earlier preferences.

To build in WSL, install VitaSDK and its libvita2d dependencies including
zlib, libpng, libjpeg and FreeType, CMake, Ninja, GNU Make, Git and Python 3.
Set `VITASDK` if it is not `/home/halwa/vitasdk`, then run
`bash vita-snes/build-frontend.sh`. The output and build directory are
separate from 00.02. [Dependency notes](../emulator/README.md) specify the
pinned core and explain the untouched local nested checkout.

## Controls and menu

Start+Select opens/closes the quick menu. A single Start or Select is delayed
up to three emulated frames so that the chord can be distinguished; a short
press is delivered as a pulse, and a held press remains held. Menu controls
remain physical even after remapping: D-pad navigates, Cross selects, Circle
backs out, Square deletes a state after confirmation. The default SNES mapping
is Cross=B, Circle=A, Square=Y, Triangle=X, D-pad=D-pad, L/R=L/R, and
Start/Select as named. All twelve actions can be remapped; assigning a shared
button asks for confirmation and triggers each assignment.

The Mother 3 touch editor supports layouts, single/double gestures, a test
mode and configurable shortcuts. Defaults are a double tap on the left for
fast-forward and on the right for the quick menu. Shortcuts formerly reserved
for GBA widescreen, shaders and color correction have been reassigned to SNES
integer scale, texture filtering and left-stick control. System > Start
Fast-forward also works when touch shortcuts are disabled. Accelerated or
muted fast-forward audio and volume are configurable. Speed is a target, not
a guarantee.

Display modes are 4:3 fit, integer pixels and stretch, with nearest or linear
filtering. Display > Theme opens a twelve-item list: use Up/Down to preview
immediately, Cross or Circle to return; touching an item previews it and the
Back footer returns. Selection persists in the existing menu settings. The
original Mother 3 colors are the default and remain unchanged. Existing 00.04
menu settings are migrated without resetting other choices. Theme names are
kept as proper names; the Theme heading follows the interface language. Themes
change the frontend only and never recolor game frames. The integrated/overlay
menu and motion settings use the original menu implementation. No expanded SNES gameplay view is implemented.

## Saves and diagnostics

Five numbered states, a quick state and an auto checkpoint use the SNES core's
serialization API. Slot thumbnails are stored separately; they are visual aids
and are not part of state validation. State containers check ROM SHA-256, core
revision, size and checksum. Loading preserves current battery SRAM. Automatic
checkpoints use a background file worker after a main-thread serialization;
intervals and notifications are configurable. Auto-resume can be Off, Ask or
Automatic. Fresh installations default to Ask with a five-minute interval;
existing 00.03 preferences are imported without changing their file. If an existing checkpoint is incompatible or corrupt, it is not
replaced automatically. Restoring a valid backup may require manual file repair.
State format compatibility across different cores or builds is not promised.

The log is `ux0:data/earthbound/earthbound.log`. It includes core/frame and
audio queue counters when diagnostics are enabled, plus errors. Failed log
writes attempt `ux0:data/earthbound-log-error.txt`. Before using any state
feature for valuable progress, test save, reload, suspend and power behavior
on the device and retain a separate in-game SRAM backup.

## Optional original menu audio

The source checkout does not include the release's prepared runtime media.
If you have the appropriate rights and the original prepared files, you can
copy all five to `ux0:data/earthbound/media/`: `menutheme.pcm`, `yes.pcm`,
`no.pcm`, `pause.pcm`, and `confirm.pcm`. They must be raw interleaved
48,000 Hz signed 16-bit little-endian stereo PCM; each effect is limited to
4 MiB. When all five files pass basic size checks at launch and the Vita audio port
opens, the adapted original menu mixer and its music/effect/confirmation
settings are enabled. Port failures are logged and the settings are hidden. Otherwise
those settings are hidden and the menu is silent. Raw PCM contains no embedded
format metadata, so the application cannot verify its sample rate or channels. This does not import or
modify the installed Mother 3 data. Startup video is not implemented.

## Tests

`python3 vita-snes/test_adapted_menu.py` exercises the adapted actual menu and
guarded Vita2D drawing paths with host stubs. `python3 vita-snes/test_auto_worker.py`
exercises its actual checkpoint worker with host storage/thread stubs. Compile and run
`vita-snes/frontend_logic_test.cpp` with C++17 and zlib,
`vita-snes/atomic_storage_test.cpp`, `vita-snes/theme_palette_test.cpp`, and
`vita-snes/audio_test.cpp` on the
host. Run `python3 vita-snes/test_theme_assets.py` for theme-name width and
localized-heading glyph checks. `state_roundtrip_test.py save /path/to/2005-core.so /path/to/rom.sfc`
and the same command with `load` compare a raw core state across separate
host processes. The raw fixture is written only in ignored `build-snes-host/`.
These checks are not Vita hardware verification.

Historical comparison notes for the 00.02/Plus builds are in
[COMPARISON.md](COMPARISON.md).
