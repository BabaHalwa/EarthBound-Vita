# EarthBound Vita v1.1.0 feature status

Implemented: Snes9x 2005 Libretro integration; SRAM with backups; five manual state slots, quick states, optional load confirmation, auto-resume and available checkpoint worker; fast-forward; Mother 3 style menus, fonts and transitions; 12 frontend themes with persistent choices; button remapping; configurable touch zones and forgiving double taps; display scaling and nearest/linear filtering; game/menu/effect volumes; packaged music/effects and skippable startup video; credits and diagnostics.

Experimental: real expanded scene rendering, 350 ms wide borders, validated game-map reconstruction, field overlays and clipped sprite recovery. User feedback supports improvements in earlier Vita builds, but late actor activation, temporary fallback and incomplete scripted scene detection remain limitations. This exact release needs hardware testing. Widescreen defaults off.

Partially implemented: common inherited translations remain; new SNES and EarthBound strings are English. Automatic checkpoint controls appear only if the worker starts successfully; clean-exit resume remains available if it cannot.

Omitted: GBA BIOS/HQ/translation-specific workflows, GBA color correction, gpSP renderer frameskip hooks, Mother 3 game-specific widescreen patches, GXP display shaders and GPU boost. No nonfunctional options for these are displayed.

Tests cover host menu behavior and allocations, settings compatibility and persistence, audio queue/resampling, gestures and shortcut conflicts. No host test establishes Vita audio-port operation, hardware decoding, physical touch feel, suspend behavior, save durability or full-speed performance. See README.md and RELEASE_NOTES.md for current controls and paths; PRESENTATION.md describes the scene rules.
