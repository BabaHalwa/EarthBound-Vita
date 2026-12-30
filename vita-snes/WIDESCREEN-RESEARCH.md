# EarthBound Vita widescreen

Open the quick menu with Start + Select. Under Display, select Wide
below Theme and press Cross, Left or Right, or tap its switch. Square
also toggles it anywhere on Display. Return to gameplay. The setting
defaults to off on first use and persists across launches.
During play, press L + R + Square together to switch views. Release all
three before using game controls. Square alone sends SNES Y as before.
Hold the right stick left and tap Square for magenta viewport guides.

To assign a touch shortcut, open Controls > Touchscreen Shortcuts.
Choose a layout, select a zone and choose Single or Double. Select the
wide rectangle with two arrows (second row, seventh icon) and verify
the label Toggle Widescreen. Enable shortcuts and return to the game.
Use that tap gesture in the selected zone. The default double tap on
the left opens fast-forward and on the right opens the menu, so choose
an unused single tap if you want to keep both.

The side borders reveal the expanded frame over 350 ms. Switching back
slides the borders inward over the same interval. The center is the native
frame. Wide output uses 342x224 with a 7:6 pixel aspect ratio. The normal
view uses your selected display scale. The Vita quick menu and thumbnails
use the native image.

Startup, battles and recognized scripted cameras use the native view.
After six stable field frames, the sides reopen if Wide is enabled.
The renderer verifies the live map before showing additional scenery.
During room changes or unsupported effects the view can close temporarily.
Characters can appear suddenly when the game activates them near the screen.
See PRESENTATION.md for the exact scene rules.

The log records activation, presentations, incomplete scanlines, unsupported
geometry, window bounds, texture failures, map reconstruction and PPU line
counts. map_mismatch_lines counts whole scanline segments rejected by the map
validation, not individual bad tiles. map_wait counts frames held at normal
width during loading. masked_tiles counts checks outside the active tileset.
recovered_obj_tiles counts sprite pieces supplied by the game but clipped
before its sprite transfer. overlay_frames counts frames with verified field text.
overlay_fallbacks counts frames with an incompatible field overlay.
These counters are cumulative. Average and peak
microseconds cover retro_run including the video callback on attempted frames.
Measured FPS is the frontend's recent guest frame rate. Compare performance
and audio with the switch on and off at normal speed.

Build with bash vita-snes/build-release.sh. See HOST-OVERDRAW.md for the renderer design.
