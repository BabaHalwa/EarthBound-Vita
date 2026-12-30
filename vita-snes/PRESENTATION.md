# Automatic presentation policy

The saved Wide preference controls the view when the field is ready. Temporary overrides leave it intact.

## Signals and rendering

EarthBound USA WRAM labels were independently resolved using Herringway/ebsrc revision c51104fc80641c14a26983a6b0d5a45210c9481d, then checked against host replays. This is reference information, not incorporated disassembly code.

- $7E4DBA enemy contact, $7E5D60 swirl countdown, $7E4DC2 battle ownership and $7E9643 active battle flag hold the presentation native from encounter through battle cleanup. Expected flag values are checked so startup's uninitialized $5555 pattern is not treated as battle.
- $7E98A5 camera mode: NPC/entity focus (2), or timed auto-scroll (1 with positive $7E98A7), requests scripted-camera native presentation. This does not classify every script or locked input state. Mode 3 is the encounter camera and is covered by contact/swirl flags.
- Startup/title/file screens begin closed. A field requires the existing full PPU layout validation, full brightness, valid party/control counts and six complete stable guest frames. Exit holds additionally wait for field/UI readiness. Unsupported/fading layouts close conservatively and are labelled fixed-layout, not claimed to be cutscenes.
- Ordinary validated field menus, phone calls and dialogue do not close just because input is locked. No input-disable flag is used as a cutscene trigger.

The core checks policy after the native render and before the extra pass, so a flag changed during the current guest frame can stop expansion immediately. During native overrides and their closing animations, extended rendering is skipped. The frontend retains cached wings briefly, inserts live native pixels, and moves the black masks over 350 ms with smoothstep. Closed overrides use the same native-center geometry to avoid an aspect/size jump. No image stretching produces extra scenery.

The slide clock is paused for the frontend menu and suspend/resume. A long frame advances it by at most 50 ms; rapid reversals continue from the current border position. State loading/reset closes and resets scene readiness; fast-forward continues classifying guest frames even when presentation is skipped. These are host/build validated behaviors, not exact-build hardware claims.

## Evidence and limitations

Repeatable Fourside Annoying Reveler and pre-Moonside Mad Taxi encounters exercise contact, swirl, battle UI/effects, victory/cleanup and returned field. Known reference-frame events are contact around movement frames 1492/1494, active battle 1677/1684 and return around 3906/3126; a second Taxi encounter also occurs. Timings depend on the exact private replay. Private ROMs, SRAM, initial states, captures and full traces are excluded from source/VPK.

The fresh-game opening replay exercised three Onett flyover/entity-focus camera sections (camera mode 2), followed by controlled field play. Ordinary phone dialogue in Onett, the drugstore and Dalaam remained wide. All nine supplied save starts were also rerun for field movement. Native video, PCM and final SRAM/WRAM/VRAM matched existing references. A 3x presentation-skip replay retained those hashes and made no extended calls in overrides.

Known scripted-camera modes are supported, not universal cutscene detection. A scene scripted entirely with ordinary camera mode and field layout may remain wide unless another readiness safeguard closes it. Full-game scripted events, bosses, ending and every battle effect are not verified. Known previous fixes (foreign-sector arrangement zero, native text clipping, rejected OAM-piece recovery) remain in place. Hardware FPS and audio improvements require Vita testing; the absence of an extended pass alone does not prove full speed.

References:
- https://github.com/Herringway/ebsrc/blob/c51104fc80641c14a26983a6b0d5a45210c9481d/src/bankconfig/common/ram.asm
- https://github.com/Herringway/ebsrc/blob/c51104fc80641c14a26983a6b0d5a45210c9481d/src/system/main.asm
- https://github.com/Herringway/ebsrc/blob/c51104fc80641c14a26983a6b0d5a45210c9481d/src/battle/init_common.asm
- https://github.com/Herringway/ebsrc/blob/c51104fc80641c14a26983a6b0d5a45210c9481d/src/overworld/camera/handle_special_camera.asm
