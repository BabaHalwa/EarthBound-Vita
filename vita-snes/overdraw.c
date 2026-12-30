// SPDX-License-Identifier: GPL-2.0-only
// Compiled in the Snes9x gfx.c translation unit for the isolated builds.
enum { margin = 43, wide_width = 342, rows = 224, stride = 360, padding = 8 };
// Main and sub screens share allocations so the core's color math can
// index both with its usual pixel and depth deltas.
static uint16_t wide_image[2 * rows][stride];
static uint8_t wide_depth[2 * rows][stride];
static ClipData native_clip[2];
static unsigned field_lines, replay_lines, mismatch_lines;
static unsigned masked_tiles, restored_objects;
static bool waiting_for_map, unsafe_overlay;
static unsigned overlay_lines;
static SGFX native_gfx;
static bool wide_requested, render_wide;
static unsigned covered, reason;

// The USA game's sprite writer computes a signed X before narrowing it to
// a byte. The writer skips positive X >= 256. Record those live entries
// in the matching staging buffer and consume them only on its OAM DMA.
typedef struct {
   SOBJ sprite;
   unsigned slot;
} EdgeObject;
typedef struct {
   EdgeObject items[128];
   unsigned count;
} EdgeList;
static EdgeList pending[2], displayed;
static SOBJ native_objects[128];

// C0:88D0 and C0:89F6 initialize the game's OAM destination pointer. A rejected
// piece does not advance the pointer, so many actors can share slot zero.
void eb_start_objects(uint16_t destination)
{
   if (wide_requested && (destination == 0x500 || destination == 0x800))
      pending[destination == 0x800].count = 0;
}

void eb_stage_object(uint32_t address)
{
   unsigned offset = address & 0xffff;
   unsigned bank = address >> 16;
   if (!wide_requested || (bank != 0 && bank != 0x7e) ||
       !((offset >= 0x500 && offset < 0x700) || (offset >= 0x800 && offset < 0xa00)) ||
       (offset & 3)) return;
   EdgeList *list = &pending[offset >= 0x800];
   unsigned slot = (offset - (offset >= 0x800 ? 0x800 : 0x500)) / 4;
   unsigned x = ICPU.Registers.A.W, source = ICPU.Registers.Y.W;
   if (x < 256 || x >= 299 || source < 0x4400 || source >= 0x5000) return;
   if (list->count >= sizeof list->items / sizeof list->items[0]) return;
   const uint8_t *data = Memory.RAM + source;
   unsigned attr = data[2];
   EdgeObject *entry = &list->items[list->count++];
   entry->slot = slot;
   SOBJ *obj = &entry->sprite;
   obj->HPos = x;
   obj->VPos = Memory.RAM[0x9f];
   obj->Name = data[1] | ((attr & 1) << 8);
   obj->Palette = (attr >> 1) & 7;
   obj->Priority = (attr >> 4) & 3;
   obj->HFlip = (attr >> 6) & 1;
   obj->VFlip = (attr >> 7) & 1;
   obj->Size = data[4] & 1;
}

void eb_object_dma(unsigned address, unsigned length)
{
   displayed.count = 0;
   if (length != 544 || (address != 0x500 && address != 0x800)) return;
   EdgeList *list = &pending[address == 0x800];
   // A repeated DMA can reuse the same buffer until the next build.
   displayed.count = list->count;
   memcpy(displayed.items, list->items, list->count * sizeof(EdgeObject));
}

static void restore_edge_objects(void)
{
   // Preserve sprite order and only use slots the game left hidden.
   for (unsigned i = 0; i < displayed.count; ++i) {
      const EdgeObject *item = &displayed.items[i];
      unsigned slot = item->slot + restored_objects;
      if (slot >= 128 || item->sprite.VPos >= rows) continue;
      unsigned free_slot = slot;
      while (free_slot < 128 && PPU.OBJ[free_slot].VPos < rows) ++free_slot;
      if (free_slot == 128) continue;
      memmove(&PPU.OBJ[slot + 1], &PPU.OBJ[slot], (free_slot - slot) * sizeof(SOBJ));
      PPU.OBJ[slot] = item->sprite;
      ++restored_objects;
   }
}

unsigned eb_overdraw_scroll(void)
{
   return LineData[0].BG[0].HOffset | ((unsigned)LineData[0].BG[0].VOffset << 16);
}

void eb_overdraw_begin(int enabled)
{
   // Fast-forward can skip presentation while the game still builds
   // the next frame's OAM. Keep tracking its DMA on those frames.
   render_wide = enabled == 1;
   wide_requested = enabled != 0;
   if (!wide_requested) {
      displayed.count = pending[0].count = pending[1].count = 0;
   }
   field_lines = replay_lines = mismatch_lines = 0;
   masked_tiles = restored_objects = 0;
   waiting_for_map = unsafe_overlay = false;
   overlay_lines = 0;
   covered = 0;
   reason = 0;
}

unsigned eb_overdraw_field_lines(void) { return field_lines; }
unsigned eb_overdraw_replay_lines(void) { return replay_lines; }
unsigned eb_overdraw_mismatch_lines(void) { return mismatch_lines; }

unsigned eb_overdraw_masked_tiles(void) { return masked_tiles; }
unsigned eb_overdraw_restored_objects(void) { return restored_objects; }
unsigned eb_overdraw_overlay_lines(void) { return overlay_lines; }
unsigned eb_overdraw_unsafe_overlay(void) { return unsafe_overlay; }
unsigned eb_overdraw_waiting(void) { return waiting_for_map; }

unsigned eb_overdraw_status(void)
{
   return reason ? reason : covered == rows ? 0 : 1;
}

const uint16_t *eb_overdraw_get(void)
{
   return render_wide && !unsafe_overlay && !eb_overdraw_status() ? &wide_image[0][padding] : NULL;
}

// US HiROM. Each map row belongs to one of eight interleaved banks.
// The game expands the current tileset's 32x32 arrangements at $7F8000.
static unsigned map_cell(unsigned x, unsigned y)
{
   const uint8_t *rom = Memory.ROM;
   unsigned table = (rom[0xa1db] | rom[0xa1dc] << 8 | rom[0xa1dd] << 16) - 0xc00000u;
   if (table > Memory.CalculatedSize - 32) return 1024;
   const uint8_t *entry = rom + table + 4 * (y & 7);
   unsigned start = (entry[0] | entry[1] << 8 | entry[2] << 16) - 0xc00000u;
   if (start > Memory.CalculatedSize - 10240) return 1024;
   unsigned index = (y / 8) * 256 + x;
   unsigned high = rom[0x175000 + index + ((y & 4) ? 0x3000 : 0)];
   return rom[start + index] | (((high >> (2 * (y & 3))) & 3) << 8);
}

static bool field_layout(unsigned first, unsigned end)
{
   if (Memory.CalculatedSize != 0x300000 || PPU.BGMode != 1 ||
       PPU.ScreenHeight != rows || PPU.ForcedBlanking ||
       IPPU.RenderedScreenWidth != 256 || IPPU.RenderedScreenHeight != rows ||
       IPPU.DoubleWidthPixels || IPPU.DoubleHeightPixels || IPPU.HalfWidthPixels ||
       GFX.r212c != 0x17 || GFX.r212d || GFX.r2130 || GFX.r2131 || GFX.Pseudo ||
       Memory.FillRAM[0x212e] || Memory.FillRAM[0x212f] || PPU.OAMPriorityRotation)
      return false;
   for (unsigned i = 0; i < 3; ++i)
      if (PPU.BG[i].BGSize || PPU.BGMosaic[i] || IPPU.Clip[0].Count[i]) return false;
   if (IPPU.Clip[0].Count[4] || IPPU.Clip[0].Count[5] ||
       PPU.BG[0].SCBase != 0x3800 || PPU.BG[1].SCBase != 0x5800 ||
       PPU.BG[0].SCSize != 1 || PPU.BG[1].SCSize != 1 ||
       PPU.BG[0].NameBase || PPU.BG[1].NameBase != 0x2000 ||
       PPU.BG[2].SCBase != 0x7c00 || PPU.BG[2].SCSize ||
       PPU.BG[2].NameBase != 0x6000) return false;
   // The camera can cross the north and west edges. PPU scroll registers
   // wrap to 16 bits, while the game's field coordinates are signed.
   int x = (int16_t)LineData[first].BG[0].HOffset;
   int y = (int16_t)LineData[first].BG[0].VOffset;
   if (x < -256 || x >= 8192 || y < -224 || y >= 10240) return false;
   for (unsigned line = first; line < end; ++line) {
      for (unsigned i = 0; i < 2; ++i)
         if ((int16_t)LineData[line].BG[i].HOffset != x || (int16_t)LineData[line].BG[i].VOffset != y)
            return false;
      if (LineData[line].BG[2].HOffset || LineData[line].BG[2].VOffset != 1)
         return false;
   }
   return true;
}

// The 32-column BG3 text map belongs to the native viewport. It can
// change independently of the validated, scrolling BG1/BG2 world.
static bool field_overlay(void)
{
   if (PPU.BGMode != 1 || PPU.BG[0].SCBase != 0x3800 ||
       PPU.BG[1].SCBase != 0x5800 || PPU.BG[2].SCBase != 0x7c00 ||
       PPU.BG[2].NameBase != 0x6000 || !(GFX.r212c & 4) ||
       PPU.ForcedBlanking || PPU.Brightness != 15) return false;
   for (unsigned i = 0; i < 29 * 64; ++i)
      if (Memory.VRAM[0xf800 + i]) return true;
   return false;
}

// EarthBound blanks sectors whose tileset differs from the current one.
// This is also how the game isolates rooms packed alongside one another.
static unsigned field_tile(int x, int y, unsigned tileset)
{
   if (x < 0 || x >= 1024 || y < 0 || y >= 1280) {
      // The game fills the space north of Onett with arrangement zero.
      // Use its live tileset and let the native comparison verify it.
      ++masked_tiles;
      return READ_2BYTES(Memory.RAM + 0x18000 + 2 * ((y & 3) * 4 + (x & 3)));
   }
   if ((Memory.ROM[0x17a800 + (y / 16) * 32 + x / 32] >> 3) != tileset) {
      ++masked_tiles;
      return 0;
   }
   unsigned cell = map_cell(x / 4, y / 4);
   if (cell >= 1024) { reason = 3; return 0; }
   unsigned index = cell * 16 + (y & 3) * 4 + (x & 3);
   return READ_2BYTES(Memory.RAM + 0x18000 + 2 * index);
}

static unsigned foreground(unsigned tile)
{
   return (tile & 1023) < 384 ? tile | 0x2000 : 0;
}

static unsigned screen_tile(unsigned base, unsigned x, unsigned y)
{
   unsigned index = (x & 31) + (y & 31) * 32 + (x & 32) * 32;
   return READ_2BYTES(Memory.VRAM + base + 2 * index);
}

static void draw_field(unsigned first, unsigned end, int camera_x, int camera_y)
{
   int left = camera_x - margin;
   int right = left + wide_width;
   unsigned tileset = READ_2BYTES(Memory.RAM + 0x436e);
   for (unsigned y = first; y < end;) {
      int world_y = camera_y + (int)y;
      unsigned lines = 8 - (world_y & 7);
      if (lines > end - y) lines = end - y;
      // Floor division keeps partial negative rows in the preceding tile.
      int ty = (world_y - (world_y & 7)) / 8;
      for (int tx = (left - (left & 7)) / 8; tx <= (right - 1) / 8; ++tx) {
         unsigned tile = field_tile(tx, ty, tileset);
         if (reason) return;
         unsigned front = foreground(tile);
         int x = tx * 8 - left;
         if (x < margin + 256 && x + 8 > margin) {
            if (screen_tile(0x7000, tx, ty) != tile ||
                screen_tile(0xb000, tx, ty) != front) { reason = 4; return; }
            if (x >= margin && x + 8 <= margin + 256) continue;
         }
         unsigned skip = x < 0 ? -x : 0;
         unsigned count = x + 8 > wide_width ? wide_width - x : 8;
         for (unsigned layer = 0; layer < 2; ++layer) {
            unsigned value = layer ? front : tile;
            if (layer && !value) continue;
            BG.TileAddress = layer ? 0x4000 : 0;
            GFX.Z1 = GFX.Z2 = (layer ? 9 : 10) + ((value & 0x2000) ? 4 : 0);
            int offset = (int)y * stride + x;
            if (skip || count != 8)
               DrawClippedTile16(value, offset, skip, count - skip, (world_y & 7) * 8, lines);
            else
               DrawTile16(value, offset, (world_y & 7) * 8, lines);
         }
      }
      y += lines;
   }
}

// Extend a window that reaches a screen edge, and translate internal
// boundaries with the native image. Preserve the game's raster changes.
static void shift_windows(void)
{
   memcpy(native_clip, IPPU.Clip, sizeof native_clip);
   for (unsigned screen = 0; screen < 2; ++screen) {
      ClipData *clip = &IPPU.Clip[screen];
      for (unsigned bg = 0; bg < 6; ++bg)
         for (unsigned i = 0; i < clip->Count[bg]; ++i) {
            if (clip->Left[i][bg]) clip->Left[i][bg] += margin;
            clip->Right[i][bg] += margin;
            if (clip->Right[i][bg] == 256 + margin) clip->Right[i][bg] += margin;
         }
   }
}

static void replay_segment(unsigned first, unsigned end)
{
   GFX.Screen = GFX.S;
   GFX.SubScreen = (uint8_t *)&wide_image[rows][padding];
   GFX.ZBuffer = GFX.DB;
   GFX.SubZBuffer = &wide_depth[rows][padding];
   GFX.Delta = GFX.DepthDelta = rows * stride;
   GFX.Pitch = GFX.Pitch2 = GFX.RealPitch = GFX.PPLx2 = stride * 2;
   GFX.ZPitch = stride;
   // The native renderer clears pairs of pixels with 32-bit writes.
   // Start with a known backdrop for masked color math and partial clips.
   for (unsigned y = first; y < end; ++y)
      for (unsigned x = 0; x < wide_width; ++x)
         wide_image[y][padding+x] = IPPU.ScreenColors[0];
   shift_windows();
   if (PPU.BGMode != 7)
      for (unsigned y = first; y < end; ++y)
         for (unsigned bg = 0; bg < 4; ++bg)
            LineData[y].BG[bg].HOffset -= margin;
   IPPU.PreviousLine = first;
   IPPU.RenderedScreenWidth = wide_width;
   eb_original_update();
   IPPU.RenderedScreenWidth = 256;
   if (PPU.BGMode != 7)
      for (unsigned y = first; y < end; ++y)
         for (unsigned bg = 0; bg < 4; ++bg)
            LineData[y].BG[bg].HOffset += margin;
   memcpy(IPPU.Clip, native_clip, sizeof native_clip);
   replay_lines += end - first;
}

void S9xUpdateScreen(void)
{
   int first = IPPU.PreviousLine, end = IPPU.CurrentLine;
   eb_original_update();
   if (!render_wide || reason) return;
   if (first != (int)covered || end <= first || end > rows) {
      reason = 1;
      return;
   }
   if (PPU.ScreenHeight != rows || IPPU.RenderedScreenWidth != 256 ||
       IPPU.RenderedScreenHeight != rows || IPPU.DoubleWidthPixels ||
       IPPU.DoubleHeightPixels || IPPU.HalfWidthPixels || IPPU.Interlace ||
       PPU.BGMode == 5 || PPU.BGMode == 6 || GFX.Pitch2 < 512) {
      reason = 2;
      return;
   }

   for (unsigned screen = 0; screen < 2; ++screen) {
      const ClipData *clip = &IPPU.Clip[screen];
      for (unsigned bg = 0; bg < 6; ++bg) {
         if (clip->Count[bg] > 6) { reason = 3; return; }
         for (unsigned i = 0; i < clip->Count[bg]; ++i)
            if (clip->Left[i][bg] > 256 || clip->Right[i][bg] > 256) {
               reason = 3;
               return;
            }
      }
   }
   native_gfx = GFX;
   SBG saved_bg = BG;
   uint8_t range = PPU.RangeTimeOver;
   GFX.S = (uint8_t *)&wide_image[0][padding];
   GFX.DB = &wide_depth[0][padding];
   GFX.PPL = stride;
   GFX.PixSize = 1;
   bool field = field_layout(first, end);
   bool overlay = field_overlay();
   memcpy(native_objects, PPU.OBJ, sizeof native_objects);
   if (field && first == 0 && end == rows && !PPU.OAMPriorityRotation)
      restore_edge_objects();
   obj_bound = wide_width;
   for (unsigned i = 0; i < 128; ++i) PPU.OBJ[i].HPos += margin;
   S9xSetupOBJ();

   // Keep the verified field reconstruction where possible. Other layouts
   // and mismatched streamed tiles use the live PPU instead of dropping out.
   if (PPU.ForcedBlanking || (PPU.BGMode == 1 && PPU.BG[0].SCBase == 0x3800 &&
       PPU.BG[1].SCBase == 0x5800 && PPU.Brightness < 15 && !field && (GFX.r212c & 3)))
      waiting_for_map = true;
   if (field) {
      for (int line = first; line < end; ++line) {
         memset(wide_depth[line], 0, stride);
         for (unsigned col = 0; col < wide_width; ++col)
            wide_image[line][padding + col] = IPPU.ScreenColors[0];
      }
      DrawOBJS(false, SUB_SCREEN_DEPTH);
      BG.TileSize = 8;
      BG.NameSelect = BG.StartPalette = 0;
      BG.DirectColourMode = false;
      draw_field(first, end, (int16_t)LineData[first].BG[0].HOffset,
                 (int16_t)LineData[first].BG[0].VOffset);
      if (reason) {
         mismatch_lines += end - first;
         waiting_for_map = true;
         reason = 0;
         field = false;
      }
   }
   if (field) {
      field_lines += end - first;
      if (overlay) overlay_lines += end - first;
   } else {
      if (restored_objects) {
         memcpy(PPU.OBJ, native_objects, sizeof native_objects);
         for (unsigned i = 0; i < 128; ++i) PPU.OBJ[i].HPos += margin;
         S9xSetupOBJ();
         restored_objects = 0;
      }
      // Never wrap the interface into the wings when the world cannot
      // be verified. The frontend can close its masks over the last
      // valid sides while showing the current native center.
      if (overlay) unsafe_overlay = true;
      else replay_segment(first, end);
   }

   memcpy(PPU.OBJ, native_objects, sizeof native_objects);
   obj_bound = 256;
   PPU.RangeTimeOver = range;
   GFX = native_gfx;
   BG = saved_bg;
   // The native pass includes BG3, its priority and every interface pixel.
   for (int line = first; line < end; ++line)
      memcpy(wide_image[line] + padding + margin, GFX.Screen + line * GFX.Pitch2, 512);
   covered = end;
}
