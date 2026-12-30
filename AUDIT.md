# v1.0.0 release audit

Built with VitaSDK GCC 15.2.0 and zlib 1.4 from the bundled pinned Snes9x and libvita2d snapshots. LiveArea supplied images already match required sizes: icon 128x128, splash 960x544, background 840x500 and gate 280x158. No resizing was required.

Passed: host audio/resampling tests, frontend input/state checks, atomic-write rollback, palette contrast, gesture/slide checks, actual gameplay-chord source checks, adapted menu tests in standard and wide configurations under ASan/UBSan, checkpoint worker queue/cancellation/drain checks. Host tests use stubs for Vita APIs and do not prove hardware behavior.

VPK checks: ZIP integrity; title EBWD00001, EarthBound, version 01.00; packaged LiveArea, prepared media identical to build outputs, eight licenses; no ROM/saves/logs. README, credits, feature notes and release notes match the committed source. Standard VPK and 00.09 rollback retained locally. Source is a clean initial snapshot without unrelated clone history, nested Git repositories, private fixtures, generated build objects or personal logs. Dependency licenses and revisions retained.

Hardware limitations and migration are documented in README and RELEASE_NOTES. Exact-release Vita verification remains outstanding.
