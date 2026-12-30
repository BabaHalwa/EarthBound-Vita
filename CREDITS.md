# EarthBound Vita credits

The Vita menu, fonts, layout, input handling and menu-audio mixer are adapted
from the Mother 3 Vita frontend by BabaHalwa and contributors, distributed
under GPL-2.0-only. The full original project is in `gpsp-native/`; the original Mother 3 runtime media are not included. Supplied EarthBound
media retains its author's rights.

EarthBound and MOTHER are associated with Shigesato Itoi, Nintendo, HAL
Laboratory and their respective contributors. No game ROM is included. Supplied LiveArea artwork depicts EarthBound;
original game imagery retains its respective rights.

Snes9x 2005 is by the Snes9x team and its listed port and Libretro
contributors; its complete upstream copyright and terms are included in
`licenses/snes9x2005.txt`. libvita2d is by xerpi and contributors; its license
is in `licenses/vita2d.txt`. VitaSDK and Libretro contributors provide the
platform interfaces. The Vita audio-buffer ownership work was informed by
RetroArch's Vita audio driver and its buffer-ownership correction.

The interface uses Fredoka, Pixelify Sans and DejaVu Sans; their notices are in
`licenses/`. The ROM identity implementation uses Brad Conte's public-domain
SHA-256; its notice is in `licenses/sha256.txt`. zlib's notice is included in
`licenses/zlib.txt`. See `licenses/GPL-2.0.txt` for the frontend license.

## EarthBound widescreen and references

The independent expanded renderer follows gpsp-native/widescreen.cpp's
validated map reconstruction design. The inherited Mother 3 implementation
acknowledges josiahg2502-glitch / Mother3Recomp as a design reference,
not incorporated source. CoilSnake contributors supplied the EarthBound
map-format references recorded in HOST-OVERDRAW.md; no CoilSnake source
is incorporated. Snes9x's renderer is reused directly for the PPU pass.

Special Thanks: deebs and in_fires.

The menu music, sound effects and EarthBound intro video are user-owned
assets supplied and authorized for conversion and packaging by the project
owner. Navigation and confirmation use yes.mp3, cancellation uses no.mp3,
menu opening uses pause.mp3; Alternate confirmation currently also uses
yes.mp3 because no separate alternate asset was supplied. Closing uses
the existing music fade. FFmpeg and libx264 are offline conversion tools.
No Mother 3 startup music or video is included.

Herringway and ebsrc contributors provided the EarthBound USA RAM-label and control-flow references used to identify battle and scripted-camera presentation. No disassembly implementation is incorporated. Reference revision c51104fc80641c14a26983a6b0d5a45210c9481d.
