# EarthBound Wide Test 00.09

Install earthbound-wide-test.vpk with VitaShell. The experimental title is
EBWD00001. Copy your tested USA ROM to ux0:data/earthbound-wide/earthbound.sfc.
The test uses the existing wide folder for SRAM, states, settings, optional
media and earthbound.log. To start from a standard save, copy earthbound.srm
from ux0:data/earthbound/ only if the destination has no save or backup you
want to keep. The standard title is EBVT00001.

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

The experiment attempts every game scene. During a blank or unverified map
load the native view can appear briefly. The wide switch stays on and the
borders slide open as soon as the next valid image arrives. In the bedroom
the left wall and door should appear as the borders slide open. Walk left to the
hallway, then continue through the house. Outside, move toward and away from
the police roadblock. Watch the right edge of the police car and barricades.
The renderer now retains all the rejected pieces even when multiple
objects use the same destination slot. Fast-forward tracks sprite
writes between presented frames.
Characters that the game stops generating can still appear abruptly.
Walk up to the north ledge behind the small house near the meteor.
Move left and right along the ridge, then head back down. Check the
sky, flowers, cliff and the characters by the crater on both sides.
The new signed scroll handling keeps the verified field path active
when the camera moves above the top edge of the map.

In a verified field, the game draws its command list, HP and money
panels and dialogue in the native center. The extra scenery and objects
remain visible at both sides. If the renderer cannot verify the world
under a field overlay, the two borders close over the last valid sides
while the interface continues updating. They reopen when safe.
With default Vita mappings, Circle sends SNES A, Cross sends B,
Triangle sends X and L sends L. Open the command list and cancel it
near the roadblock, then talk to the officer. Check that neither the
text nor a second copy of a panel appears in the margins.

Other scenes can still show repeated tiles, missing objects and incomplete
effects at the edges. A blank screen can have blank margins. Try the opening, indoor rooms, dialogue,
outdoor walks, encounters and battles. Use the same switch to return to
normal if a scene becomes unusable.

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

Build with bash vita-snes/build-wide-research.sh after preparing the pinned
libvita2d as described by build-frontend.sh. See HOST-OVERDRAW.md for the
host scenario, data layout and design references.
