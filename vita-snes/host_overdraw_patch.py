#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Apply the EarthBound renderer to a disposable pinned Snes9x archive."""
from pathlib import Path
import sys

root = Path(sys.argv[1])
gfx = root / 'source/gfx.c'
source = gfx.read_text()
if 'eb_original_update' in source:
    raise ValueError('Start from a clean copy of gfx.c')
source = source.replace('void S9xUpdateScreen(void)\n{', 'static void eb_original_update(void)\n{')
# Only the extra pass uses the wider OBJ clipping bounds.
source = source.replace('void S9xSetupOBJ(void)', 'static bool eb_skip_center;\nstatic int obj_bound = 256;\nvoid S9xSetupOBJ(void)')
source = source.replace('HPos <= 256)', 'HPos <= obj_bound)')
source = source.replace('GFX.OBJWidths[S] >= 257)', 'GFX.OBJWidths[S] >= obj_bound + 1)')
source = source.replace('(257 - HPos + 7)', '(obj_bound + 1 - HPos + 7)')
# Six clip intervals can produce twelve edges plus a sentinel.
source = source.replace('} Windows[7];', '} Windows[13];')
source = source.replace('WinIdx < 7', 'WinIdx < 13')
source = source.replace('Windows[0].Pos = 1000;', 'memset(Windows, 0, sizeof Windows);\n      for (i = 0; i < 13; ++i) Windows[i].Pos = 1000;')
source = source.replace('Windows[1].Pos = 256;', 'Windows[1].Pos = obj_bound;')
source = source.replace('X <= 256 && X < PPU.OBJ', 'X <= obj_bound && X < PPU.OBJ')
source = source.replace('--t < 0 || X == 256)', '--t < 0 || X == obj_bound)')
source = source.replace('for (S = GFX.OBJLines[Y].OBJ[I].Sprite; S >= 0 && I < 32; S = GFX.OBJLines[Y].OBJ[++I].Sprite)',
                        'for (; I < 32 && (S = GFX.OBJLines[Y].OBJ[I].Sprite) >= 0; ++I)')
source = source.replace('            if (X >= NextPos)',
                        '            if (eb_skip_center && X >= 43 && X + 8 <= 299) continue;\n            if (X >= NextPos)', 1)
# The original renderer uses a fixed width in its tile, affine and
# backdrop loops. Only the scratch pass sets obj_bound to 342.
source = source.replace('Right = 256', 'Right = obj_bound')
# A 342-pixel span can cross two 32-tile screen blocks. The native
# loop only checks the first wrap, so keep the quotient in range.
start = source.index('static void DrawBackground(uint32_t')
end = source.index('#define RENDER_BACKGROUND_MODE7', start)
background = source[start:end]
background = background.replace('Quot++;', 'Quot = (Quot + 1) & (OffsetMask >> 3);')
background = background.replace('Quot++, C--', 'Quot = (Quot + 1) & (OffsetMask >> 3), C--')
source = source[:start] + background + source[end:]
source = source.replace('d + 256 * x2', 'd + obj_bound * x2')
source = source.replace('xx = startx + CLIP_10_BIT_SIGNED', 'xx = startx - (obj_bound - 256) / 2 + CLIP_10_BIT_SIGNED')
assert 'static int obj_bound'  in source and 'static void eb_original_update' in source
gfx.write_text(source + '\n' + Path(__file__).with_name('overdraw.c').read_text())
link = root / 'link.T'
link.write_text(link.read_text().replace('retro_*;', 'retro_*; eb_overdraw_*;'))

# Capture the game's own sprite data before its 8-bit X rejection.
# Synchronize the shadow records to the double-buffered OAM DMA.
getset = root / 'source/getset.c'
code = getset.read_text()
entry = 'void S9xSetByte(uint8_t Byte, uint32_t Address)'
assert code.count(entry) == 1
code = code.replace(entry, 'extern void eb_stage_object(uint32_t address);\n' + entry)
marker = '      *SetAddress = Byte;'
assert code.count(marker) == 1
code = code.replace(marker, marker + '''
      if (ICPU.Registers.PB == 0xc0 && CPU.PCAtOpcodeStart == Memory.ROM + 0x8d42)
         eb_stage_object(Address);''')
entry = 'void S9xSetWord(uint16_t Word, uint32_t Address)'
assert code.count(entry) == 1
code = code.replace(entry, 'extern void eb_start_objects(uint16_t destination);\n' + entry)
marker = '      *(SetAddress + 1) = Word >> 8;\n#endif'
assert code.count(marker) == 1
code = code.replace(marker, marker + """
      if ((Address & 0xffff) == 3 && ICPU.Registers.PB == 0xc0 &&
          (CPU.PCAtOpcodeStart == Memory.ROM + 0x88d0 ||
           CPU.PCAtOpcodeStart == Memory.ROM + 0x89f6))
         eb_start_objects(Word);""")
getset.write_text(code)
dma = root / 'source/dma.c'
code = dma.read_text()
entry = '            case 0x04:\n               do'
assert code.count(entry) == 1
code = code.replace(entry, '''            case 0x04:
               {
                  extern void eb_object_dma(unsigned address, unsigned length);
                  eb_object_dma(p, count);
               }
               do''')
dma.write_text(code)
