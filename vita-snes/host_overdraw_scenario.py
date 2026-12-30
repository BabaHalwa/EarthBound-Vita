# SPDX-License-Identifier: GPL-2.0-only
import ctypes as C, pathlib, sys, struct, hashlib, time
lib=C.CDLL(str(pathlib.Path(sys.argv[1]).resolve())); rom=pathlib.Path(sys.argv[2]).resolve(); tag=sys.argv[3]
ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p); VIDEO=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t); SAMPLE=C.CFUNCTYPE(None,C.c_int16,C.c_int16); BATCH=C.CFUNCTYPE(C.c_size_t,C.POINTER(C.c_int16),C.c_size_t); POLL=C.CFUNCTYPE(None); INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
pathlib.Path('build-snes-host').mkdir(exist_ok=True)
pathlib.Path('build-overdraw-host').mkdir(exist_ok=True)
mode=sys.argv[4] if len(sys.argv)>4 else 'wide'
assert mode in ('normal', 'wide')
output = pathlib.Path('build-overdraw-host/rooms')
if tag in ('dialogue','return','edges','indoor-ui','outdoor-ui','north'):
    output = output / tag
output.mkdir(exist_ok=True)
reference = bytearray() if mode == 'normal' else (output / f'reference-{tag}.bin').read_bytes()
index = 0
frame = pressed = 0
native = None
video_digest = hashlib.sha256()
audio_digest = hashlib.sha256()
saveframes = {11440, 11560, 11570, 11595, 11600, 12400, 12550, 12600, 12650, 12700, 12750, 13500, 18355, 18356, 18368, 18500, 18600, 18636, 18700, 100, 1000, 1600, 2400, 3400, 8750, 9500, 10000, 10500, 10750, 12500, 13100, 16450, 16600, 16900, 17050, 17350, 17500, 18000, 18100, 18400}
walk_start = 16880
walk_end = 17400
route = tag in ('route','dialogue','edges','outdoor-ui','north')
if tag == 'north':
    last_frame = 19780
    saveframes = {19490,19510,19519,19520,19540,19550,19560,19580,19600,19620,
                  19652,19653,19670,19690,19700,19710,19720,19780}
elif tag == 'indoor-ui':
    last_frame = 16880
    saveframes = {15499,15504,15505,15550,15605,15640,15670,15839,15845,15870,
                  15950,16040,16100,16240,16400,16601,16602,16650,16690,16700,16820,16865,16880}
elif tag == 'outdoor-ui':
    last_frame = 19520
    saveframes = {18648,18653,18654,18680,18730,18742,18760,18775,18795,18990,
                  19004,19010,19040,19150,19250,19300,19400,19460,19490,19520}
elif tag == 'edges':
    last_frame = 19000
    saveframes = {18000,18200,18646,18648,18663,18664,18700,18749,18750,18757,18762,18770,18800,18900,19000}
elif tag == 'return':
    last_frame = 13100
    saveframes = {12600,12650,12700,12750,12850,12875,12900,12925,12950,13000,13050,13100}
elif tag == 'dialogue':
    last_frame = 19300
    saveframes = {18400,18600,18700,18800,18900,19000,19200,19300}
else:
    last_frame = 18700 if route else 17600
@ENV
def env(cmd,p):
    if cmd==10:
        rgbfmt=C.cast(p,C.POINTER(C.c_int))[0]; return rgbfmt==2
    if cmd in (9,31): C.cast(p,C.POINTER(C.c_char_p))[0]=b'/tmp'; return True
    return False
@VIDEO
def vid(p,w,h,pitch):
    global native
    if p and (w,h)==(256,224):
        native = b''.join(C.string_at(p+y*pitch,512) for y in range(h))
        video_digest.update(native)
@SAMPLE
def sample(l,r): pass
@BATCH
def batch(p,n):
    audio_digest.update(C.string_at(p,n*4))
    return n
@POLL
def poll(): pass
@INPUT
def inp(port,device,index,id): return int(port==0 and device==1 and id==pressed)
for name,cb in [('retro_set_environment',env),('retro_set_video_refresh',vid),('retro_set_audio_sample',sample),('retro_set_audio_sample_batch',batch),('retro_set_input_poll',poll),('retro_set_input_state',inp)]: getattr(lib,name)(cb)
class Game(C.Structure): _fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
raw=rom.read_bytes(); buf=C.create_string_buffer(raw); game=Game(str(rom).encode(),C.cast(buf,C.c_void_p),len(raw),None)
lib.retro_init(); lib.retro_load_game.argtypes=[C.POINTER(Game)]; lib.retro_load_game.restype=C.c_bool
assert lib.retro_load_game(C.byref(game))
lib.retro_get_memory_data.restype = C.c_void_p
lib.retro_get_memory_size.restype = C.c_size_t
if mode == 'wide':
    lib.eb_overdraw_get.restype = C.c_void_p
    lib.eb_overdraw_scroll.restype = C.c_uint

def capture(path, data, width):
    rgb = bytearray()
    for (v,) in struct.iter_unpack('<H',data):
        rgb.extend(((v>>11)*255//31, ((v>>5)&63)*255//63, (v&31)*255//31))
    path.write_bytes(f'P6\n{width} 224\n255\n'.encode() + rgb)

results = {}
previous = None
checked_columns = 0
left_columns = 0
timed = 0
map_wait = mismatches = sprite_count = 0
overlays = unsafe_overlays = 0
for frame in range(last_frame+1):
    # Fresh RAM; select New Game, medium text, stereo; move down in color menu,
    # confirm; then move right and select two letters in name entry.
    presses=((900,3),(1200,8),(1500,8),(1800,8),(2100,8),(2400,5),(2550,8),(3200,7),(3240,8),(3300,7),(3340,8))
    pressed=next((button for start,button in presses if start<=frame<start+6),-1)
    if 3451<=frame<8250:
        phase=(frame-3451)%360
        pressed=5 if phase in (0,20,40,60,80) else 8 if phase in (120,) else 3 if phase in (160,) else -1
    if frame==8400: pressed=8
    if 12400<=frame<12600: pressed=6
    if 12700<=frame<12900: pressed=5
    if 13000<=frame<13200: pressed=6
    if 13250<=frame<13500: pressed=4
    if 13600<=frame<13800: pressed=5
    if 13900<=frame<14100: pressed=6
    if 14200<=frame<14400: pressed=5
    if 14500<=frame<14700: pressed=6
    if 14800<=frame<15000: pressed=5
    if 15100<=frame<15300: pressed=7
    if 15400<=frame<15600: pressed=5
    if 16010<=frame<16450: pressed=7
    if 16500<=frame<16800: pressed=4
    if 16900<=frame<17200: pressed=7
    if 17300<=frame<17600: pressed=5
    if route:
        for start, end, button in [(17410,17500,6),(17500,17660,5),(17660,17850,7),
                                   (17850,18050,6),(18050,18350,5),(18350,18501,7)]:
            if start <= frame < end:
                pressed = button
    elif frame == 17410:
        pressed = 8
    if tag == 'dialogue' and frame >= 18117:
        if frame < 18450:
            pressed = 6
        elif frame < 18600:
            pressed = 4
        elif frame < 18640:
            pressed = 6
        elif frame < 18800:
            pressed = 4
        elif frame < 19100:
            pressed = 6
        else:
            pressed = 8 if frame % 30 == 0 else -1
    if tag == "route" and frame>=18501: pressed=6
    if tag == "edges" and frame>=18501: pressed=6 if frame<18701 else 7
    if tag == 'return' and frame >= 12780:
        pressed = 4 if frame < 12810 else 7
    if tag == 'north' and frame>18100:
        # Walk along the hill. Position only the private host session at
        # the hilltop so this test does not depend on an existing save.
        if frame==19201:
            ram = lib.retro_get_memory_data(2)
            assert C.string_at(ram+0x4386,4)==struct.pack('<HH',2168,203)
            for addr in (0xbbe,0x1dae,0x221c,0x221e,0x9877):
                C.memmove(ram+addr,struct.pack('<H',1928),2)
            for addr in (0xbfa,0x1da2,0x1dbc,0x987b):
                C.memmove(ram+addr,struct.pack('<H',150),2)
            for addr in range(0x5762,0x57c2,12):
                C.memmove(ram+addr,struct.pack('<HH',1928,150),4)
        pressed = -1
        for end,button in ((18200,6),(18213,5),(18533,6),(18563,4),(18833,6),
                           (19033,4),(19068,7),(19108,4),(19132,7),(19157,4),
                           (19197,7),(19260,4),(19310,7),(19370,6),(19450,5),
                           (19550,4),(19615,6),(19680,7),(19780,5)):
            if frame<=end:
                pressed=button
                break
    if tag == 'indoor-ui' and frame>=15400:
        # Open and cancel the command list, hold X, then face Mom and talk with L.
        pressed = 5 if frame<15600 else -1
        if frame==15500: pressed=8
        if frame==15600: pressed=0
        if 15640<=frame<15740: pressed=9
        if 15800<=frame<15825: pressed=7
        if frame==15840: pressed=10
        if frame in (16020,16070,16110,16150,16200,16240,16300,16350,16400,
                     16450,16500,16550,16600,16650,16700): pressed=8
        if 16835<=frame<16870: pressed=9
    if tag == 'outdoor-ui' and frame>=18350:
        # Stop with the police car at the right edge. Open, cancel and try X.
        # Walk to the officer, face down, and use L to start a conversation.
        pressed = 7 if frame<18490 else 6 if frame<18648 else -1
        if frame==18650: pressed=8
        if frame==18740: pressed=0
        if 18760<=frame<18785: pressed=9
        if 18800<=frame<18897: pressed=7
        if 18897<=frame<18940: pressed=5
        if frame==19000: pressed=10
        if frame in (19250,19300,19350,19400,19450): pressed=8
        if frame==19490: pressed=0
    native = None
    if mode == 'wide':
        lib.eb_overdraw_begin(1)
    start = time.perf_counter()
    lib.retro_run()
    if walk_start <= frame <= walk_end:
        timed += time.perf_counter() - start
    if native is None:
        if mode == 'wide':
            assert not lib.eb_overdraw_get(), frame
        continue
    if mode == 'normal':
        reference.extend(hashlib.sha256(native).digest())
        if frame in saveframes:
            capture(output / f'original-{frame}.ppm', native, 256)
        continue
    assert reference[index:index+32] == hashlib.sha256(native).digest(), f'Native mismatch at {frame}'
    index += 32
    status = lib.eb_overdraw_status()
    results[status] = results.get(status,0) + 1
    base = lib.eb_overdraw_get()
    map_wait += lib.eb_overdraw_waiting()
    mismatches += lib.eb_overdraw_mismatch_lines()
    sprite_count += lib.eb_overdraw_restored_objects()
    overlays += bool(lib.eb_overdraw_overlay_lines())
    unsafe_overlays += bool(lib.eb_overdraw_unsafe_overlay())
    if tag == 'route' and frame in (11560,11570,11595,12650):
        assert lib.eb_overdraw_scene() and not base, frame
    if lib.eb_overdraw_scene():
        assert not base and not lib.eb_overdraw_field_lines() and not lib.eb_overdraw_replay_lines(), frame
        continue
    if tag == 'return' and frame in (12925,12950,13000,13050,13100):
        assert lib.eb_overdraw_field_lines() == 224 and not lib.eb_overdraw_waiting(), frame
    if tag == 'route' and frame in (12400,12500,12550,12600,12700,12750,13500):
        assert lib.eb_overdraw_field_lines() == 224 and not lib.eb_overdraw_waiting(), frame
    if tag == 'route' and frame in (18355,18356,18368,18636):
        assert lib.eb_overdraw_restored_objects(), frame
    if tag in ('indoor-ui','outdoor-ui'):
        if frame in saveframes:
            print('ui',frame,lib.eb_overdraw_overlay_lines(),lib.eb_overdraw_unsafe_overlay(),
                  lib.eb_overdraw_mismatch_lines(),lib.eb_overdraw_waiting(),flush=True)
        # The overlay must not switch the field back to tiled PPU replay.
        regions = ((15504,15550),(15845,16601)) if tag=='indoor-ui' else ((18654,18730),(19010,19400))
        if any(start<=frame<=end for start,end in regions):
            assert base and lib.eb_overdraw_overlay_lines()==224, frame
            assert lib.eb_overdraw_field_lines()==224 and not lib.eb_overdraw_waiting(), frame
        if frame in (15605,16820,18742,19520):
            assert base and lib.eb_overdraw_field_lines()==224 and not lib.eb_overdraw_overlay_lines(), frame
        if 18654<=frame<=18730:
            assert lib.eb_overdraw_restored_objects()>=6, frame
    if tag == 'north' and frame>=19490:
        # Check the map on both sides of the unsigned scroll wrap.
        scroll=lib.eb_overdraw_scroll()
        x,y=struct.unpack('<hh',struct.pack('<I',scroll))
        assert base and lib.eb_overdraw_field_lines()==224, (frame,x,y)
        assert not lib.eb_overdraw_waiting(), (frame,x,y)
        if frame in (19520,19540,19560,19620,19670,19700):
            assert y<0, (frame,x,y)
        if frame in (19520,19540,19670,19700):
            assert lib.eb_overdraw_restored_objects()>=5, frame
    if tag == 'edges':
        # Several consecutive rejected objects share the same OAM slot.
        # Count each piece once, including the walking NPC at the turn.
        expected = {18000:0, 18200:8, 18646:7, 18648:9, 18663:7, 18664:8,
                    18700:2, 18750:9, 18757:7, 18762:8, 18770:6, 18800:0}
        if frame in expected:
            assert lib.eb_overdraw_restored_objects() == expected[frame], frame
    if frame in saveframes:
        print('sample',frame, status,lib.eb_overdraw_field_lines(),lib.eb_overdraw_replay_lines(),
              lib.eb_overdraw_mismatch_lines(),lib.eb_overdraw_waiting(),lib.eb_overdraw_restored_objects(),flush=True)
    if walk_start <= frame <= walk_end:
        assert base, (frame,status)
    if not base:
        continue
    expanded = b''.join(C.string_at(base+y*720,684) for y in range(224))
    assert b''.join(expanded[y*684+86:y*684+598] for y in range(224)) == native, frame
    if tag == 'route' and frame in (11570,11595,12400):
        # Bedroom occupies sector 31,8. The next sector is outside the map.
        assert all(not any(expanded[y*684+598:y*684+684]) for y in range(224)), frame
    if tag in ('indoor-ui','outdoor-ui'):
        # At a stationary camera, the text map must not alter either side.
        if frame in (15499,18653):
            before_ui = expanded
        if frame in (15504,15550,15605,18654,18680,18742):
            for y in range(224):
                for start in (y*684, y*684+598):
                    assert expanded[start:start+86]==before_ui[start:start+86], (frame,y)
    if frame in saveframes:
        capture(output / f'game-{frame}.ppm',expanded,342)
    if tag in ('route','edges') and frame in (18500,18520,18540,18560):
        scroll = lib.eb_overdraw_scroll()
        if frame != 18500:
            old_scroll, old_pixels = previous
            dx = old_scroll - scroll
            assert 0 < dx <= 43
            # Compare the left margin with the same world pixels after panning.
            # The walking character in the upper part of this scene can animate.
            for y in range(104,224):
                assert old_pixels[y*684+86-2*dx:y*684+86] == native[y*512:y*512+2*dx], (frame,y)
            left_columns += dx
        previous = scroll, expanded
    if frame in (16900,16920,16940,16960):
        scroll = lib.eb_overdraw_scroll()
        if previous:
            old_scroll, old_pixels = previous
            dx = scroll - old_scroll
            assert 0 < dx <= 43
            for y in range(224):
                assert old_pixels[y*684+598:y*684+598+2*dx] == native[(y+1)*512-2*dx:(y+1)*512], (frame,y)
            checked_columns += dx
        previous = scroll, expanded
if mode == 'wide':
    assert index == len(reference)
else:
    (output / f'reference-{tag}.bin').write_bytes(reference)
print('status totals',results, 'confirmed right columns',checked_columns,'confirmed left columns',left_columns, 'wait frames',map_wait, 'mismatched lines',mismatches, 'recovered OBJ entries',sprite_count)
print('overlay frames',overlays,'unsafe overlays',unsafe_overlays)
hashes = [video_digest.hexdigest(), audio_digest.hexdigest()]
print('video', hashes[0], 'audio', hashes[1])
for bank in (0,2,3):
    data = C.string_at(lib.retro_get_memory_data(bank),lib.retro_get_memory_size(bank))
    hashes.append(hashlib.sha256(data).hexdigest())
    print('memory',bank,hashes[-1])
report = output / f'hashes-{tag}.txt'
if mode == 'normal':
    report.write_text(' '.join(hashes))
else:
    assert report.read_text().split() == hashes, 'Video, audio or memory mismatch'
if last_frame >= walk_end:
    print('host seconds for 521 frames',round(timed,4))
lib.retro_unload_game()
lib.retro_deinit()
