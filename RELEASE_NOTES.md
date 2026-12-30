# EarthBound Vita v1.0.0

First EarthBound release: Snes9x 2005 with the adapted Mother 3 Vita frontend, configurable controls and touch zones, themes, menu music and effects, skippable intro, SRAM and states, diagnostics, and optional experimental widescreen.

Install earthbound-vita.vpk. Title ID EBWD00001 and ux0:data/earthbound-wide/ are retained from Wide Test; existing test data remains in place. The standard EBVT00001 app is separate. Back up data before updating. Supply your own EarthBound USA ROM at ux0:data/earthbound-wide/earthbound.sfc.

Compared with 00.09: release branding/version, supplied LiveArea icon/background/startup artwork, bundled pinned dependency sources and a reproducible release build. Existing widescreen renderer, saves and menu behavior are retained. No new renderer changes are claimed.

Controls: Start+Select menu; L+R+Square together toggles widescreen; right-stick left+Square toggles guides. Display and assignable touch widescreen actions persist the same preference. Both double taps can land anywhere within the same configured zone. Onett Blue defaults only when there is no saved theme. Intro is skippable with Cross/Start and can be disabled in System.

The field renderer preserves the native image and reconstructs side scenery. Other scenes can have repeated tiles, incomplete effects or fallback. Some characters activate too late to fill the expanded view. Snes9x 2005 sound accuracy limitations remain. Checkpoint availability depends on the device's worker thread startup.

Build and host checks cover frontend/settings migration, touch recognition, chord suppression, slide timing, media decoding, archive contents and licenses. Historical host replays compared native video, audio and memory against the stock core; user Vita feedback covers earlier widescreen builds, not this exact release. Release LiveArea, intro/audio playback, gesture feel, transition smoothness and performance need physical Vita testing. No full-speed guarantee is made.

Special Thanks: deebs and in_fires. See packaged credits and licenses for frontend, Snes9x/Libretro, libvita2d, VitaSDK, fonts, zlib and SHA-256; CoilSnake is credited for map-format documentation. Source media is supplied and authorized by the project owner. No ROM or saves are included.
