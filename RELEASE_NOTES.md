# EarthBound Vita v1.1.0

Install **earthbound-vita.vpk** with VitaShell. This updates EarthBound (EBWD00001, version 01.10). Place your own uncompressed USA ROM at `ux0:data/earthbound/earthbound.sfc`. Your battery save lives at `ux0:data/earthbound/earthbound.srm`. Settings, states and logs use the same directory.

The app starts directly with the files in that folder. It leaves older test folders alone. If your only save is outside this folder, copy it into an empty destination before playing. Keep both copies if you have different playthroughs.

- **Widescreen** ? L + R + Square toggles the saved preference. The notification reads ?Widescreen On? or ?Widescreen Off?. Display and touch controls use the same setting.
- **Scene handling** ? The borders close for startup, battles and recognized scripted cameras. The field view reopens after validation. The extra render pass stops during these overrides.
- **Field rendering** ? Corrected terrain at tileset boundaries, retained clipped sprite pieces and kept field dialogue centered. Grouped map lookups and skipped hidden sprite drawing.
- **Audio and timing** ? Fixed a menu exit path that could leave game audio stopped. Reduced redundant graphics work and added per-interval timing and audio queue diagnostics.
- **Frontend** ? Start + Select opens the quick menu. The release includes the existing themes, touch editor, save states, intro, menu music, sound effects and LiveArea artwork.

Widescreen remains experimental. Some characters appear late and scripted scenes can still show artifacts. Sound effects may differ from original hardware. Host checks covered startup, save handling, menu controls, scene changes and renderer comparisons. The final build needs Vita testing for performance, audio recovery and physical controls.

Special Thanks to **deebs** and **in_fires**. See the included credits and licenses for contributor and dependency details.
