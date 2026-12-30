# EarthBound field renderer

The isolated Vita and Linux builds apply host_overdraw_patch.py to a disposable
archive of Snes9x 2005. The core calls the original renderer first. The extra
pass uses a separate RGB565 buffer and depth buffer with padded rows.
Snes9x re-evaluates the current sprite list with a 43-pixel offset and a
342-pixel clip boundary. The pass restores the original positions and renderer
state. It copies the native image into the center after drawing the margins.

The design follows gpsp-native/widescreen.cpp. It checks the game's map against
the visible tilemaps before rendering extra scenery. EarthBound's camera uses
the BG1 and BG2 scroll coordinates. The map index comes from the user ROM,
and the live 32x32 arrangements come from work RAM at $7F8000. Each 8x8 tile
uses the current Snes9x graphics cache and palette. The foreground uses the
same tile with high priority for indices below 384. Both layers are checked
against the native VRAM entries with the SNES screen block wrap applied.

The game blanks map sectors when the tileset in the sector table at ROM
offset 0x17a800 differs from the active tileset at $7E436E. The renderer
uses the active tileset arrangement zero for those sectors, retaining its
4x4 subtile phase. Literal tile zero is not generally the same filler. At the outside of the map
it uses the live tileset's arrangement zero, checked against both PPU
layers wherever the boundary crosses the native screen.
A camera at X=8008 can show the rightmost room without wrapping into a
different room. The same logic applies to the bedroom, stairs, hallway
and outdoor maps. A single failed tile comparison rejects a whole segment
and adds its height to map_mismatch_lines. A blank or uncertain map holds
the view closed until the next valid image, then reopens over 350 ms.

At frame 17050 the rightmost six extra tile columns disagreed with the live
map across all 29 tile rows. The game streams a narrower strip than the
expanded view. Object availability also changes. The two entries at X=-64
at frame 16900 disappeared from the object list by frame 16920. The renderer
can show sprites still supplied by the game, including the character at
the left of frame 18000. The USA game computes sprite pieces at $C08D42 and rejects positive
X coordinates above 255 before submitting OAM. The experiment reads the
game's current sprite record and full X at that write, then pairs the record
with the $0500 or $0800 staging buffer when the game transfers it to OAM.
The scratch pass restores pieces at X=256 through 298 with the game's
palette, tile index, size, flips and depth. It restores the native sprite
list before returning. Objects absent from the game's sprite generation
remain unavailable. This hook does not change the ROM or guest state.

The scene policy in PRESENTATION.md gates the field renderer. It tests world scroll, display registers and tile matches. The earlier live PPU path handled other
layouts, including non-field menus, fades, windows, color math and affine backgrounds.
It replays each native raster segment into padded scratch buffers, shifting
scroll and clipping coordinates and extending the horizontal drawing limit.
The native center is copied last. Interlace, high resolution, incomplete frames
and invalid clip bounds retain the native view. The game may reuse or wrap
tilemaps outside the original screen, producing visible duplicates and seams.

## Reproduction on Linux or WSL

Run bash vita-snes/build-host-overdraw.sh. Build the stock Linux Snes9x 2005
library from the same revision with these commands in the release source folder.

    mkdir -p build-snes-host/core
    cp -a third-party/snes9x2005/. build-snes-host/core/
    make -C build-snes-host/core -j2 platform=unix
 With one USA ROM in
rom/, run these commands from the repository root.

    python3 vita-snes/host_overdraw_scenario.py build-snes-host/core/snes9x2005_libretro.so rom/*.sfc route normal
    python3 vita-snes/host_overdraw_scenario.py build-overdraw-host/core/snes9x2005_libretro.so rom/*.sfc route wide

Repeat both runs with return instead of route to walk back into the bedroom
from the hall, or dialogue to visit the neighboring house and open a dialogue box.
The script starts a fresh game in memory, walks out of the house and compares
every native frame, expanded center, audio and memory. The route test checks the bedroom fade, the exit into the hallway, both
directions at the police roadblock and the right strip against subsequently
visible pixels at three camera positions.
The stock and expanded PPM files and private comparison data stay under the
ignored build-overdraw-host/rooms folder. Host wall times include Python callbacks. The route and dialogue tests cover the opening, rooms, transitions, menus and outdoor movement. They do not reach a battle.

Map format references used for the independent implementation

- https://github.com/pk-hack/CoilSnake/blob/master/coilsnake/modules/eb/MapModule.py
- https://github.com/pk-hack/CoilSnake/wiki/Tile-Data

Snes9x 2005 retains its original copyright and license. The frontend and
extension use GPL-2.0-only. See CREDITS.md and the packaged licenses.


## Roadblock replay

Run host_overdraw_scenario.py with the new edges tag in place of route.
Generate the normal reference first using the unmodified core, then run
the wide core against it. The replay walks left past the roadblock, turns
at frame 18701 and walks right again. Check the car, barricade and
officer around frames 18648, 18664 and 18750. The game reuses its OAM
cursor when rejecting a tile, even across distinct objects. Reset the
capture list at the game's destination pointer initialization ($C088D0 and $C089F6)
instead of inferring a new list from source order. The game copies 544
bytes to OAM from either $0500 or $0800. The extra objects are inserted
only for the scratch pass in the game's original order.


## Field menus and conversation

Run both normal and wide as above with indoor-ui and outdoor-ui instead
of route. In the living room, the script opens and cancels the command
list, then talks to Mom. Outside it opens the list with the car in the
right margin, cancels it, then walks up to the officer and talks to him.
The script also sends SNES X. The command list in these scenes opens
with SNES A. SNES B brings up the status panels from the field.

On these frames BG1 and BG2 share the same scroll, with no window masks,
subscreen or color math. The text map at VRAM $F800 is 32 columns wide.
In 00.06, nonzero BG3 entries forced a replay of all layers, wrapping
the interface and unstreamed map tiles and skipping edge-object recovery.
The 00.07 field path validates the world independently of BG3, draws
the extra scenery and sprites, then copies the native frame, including
text and its original layering. Tests compare both margins pixel by
pixel before, during and after the command list and check the active
field path during conversations. The normal reference covers all
native video, audio, SRAM, WRAM and VRAM.


## North edge and actor activation

Use the north tag in the normal and wide commands. The script walks
to the hill and then sets the position in the private host session at
frame 19201. It waits for the game to stream the new location and walks
up to the ridge, left, right and back down. No position patch is part of
the emulator or the VPK. The test checks the field path from frame 19490
and the native image and memory against the unmodified core.

BG1 and BG2 scroll vertically through zero. At frame 19520 the camera
is at (1816, -3), encoded as 65533 in the vertical scroll register.
The old unsigned check selected PPU replay, exposing unrelated tilemap
columns and bypassing the edge sprites. The new path interprets signed
scroll and uses floor division for partial rows. The north sky is the
live arrangement zero, with tile $0C14 on BG1 and $2C14 on BG2.

At the right edge on the return walk the game assigns a new actor at
world X=2080 in its object table. The first submitted piece starts at
X=2064. It is already 12 pixels inside the expanded area at frame 19653.
This differs from a lost OAM piece. The game allocates an object slot,
graphics resources and a script together. The renderer cannot safely
run those scripts early or supply an actor that the game has not created.

## Local save-suite boundary regression

The 8 KiB battery-save suite exposed native comparisons failing where
neighboring sectors select another tileset. At the Brick Road boundary,
33 native tiles use arrangement-zero tile $0D4B, not zero; Dungeon Man
has 261 matching examples, and the Lost Underworld boundary has 32
using $0867. Every recorded mismatch matched the appropriate subtile
of arrangement zero. The field validator remains mandatory.

The PPU scratch pass now restricts the dedicated BG3 interface layout
(mode 1, SCBase $7C00, NameBase $6000, 32 columns, scroll 0/1) to
the original viewport and intersects any existing layer windows.
This removes startup-panel duplication; some battle margin fragments
remain. No actor activation or game-state changes are made. Private
fixtures, captures and detailed local results stay outside source.
