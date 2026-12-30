import ctypes as C, pathlib, sys, struct, math, hashlib
lib=C.CDLL(str(pathlib.Path(sys.argv[1]).resolve())); rom=pathlib.Path(sys.argv[2]).resolve(); tag=sys.argv[3]
ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p); VIDEO=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t); SAMPLE=C.CFUNCTYPE(None,C.c_int16,C.c_int16); BATCH=C.CFUNCTYPE(C.c_size_t,C.POINTER(C.c_int16),C.c_size_t); POLL=C.CFUNCTYPE(None); INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
frame=0; pressed=0; rgbfmt=0; captured=None; total=0; energy=0; peak=0; window_frames=0; digest=hashlib.sha256(); capture=bytearray()
saveframes=set(range(2399, 2451)) | {2500,2550,2750,3000,3100,3200,3240,3300,3340,3400}
@ENV
def env(cmd,p):
    global rgbfmt
    if cmd==10:
        rgbfmt=C.cast(p,C.POINTER(C.c_int))[0]; return rgbfmt==2
    if cmd in (9,31): C.cast(p,C.POINTER(C.c_char_p))[0]=b'/tmp'; return True
    return False
@VIDEO
def vid(p,w,h,pitch):
    global captured
    if not p or frame not in saveframes: return
    b=C.string_at(p,pitch*h); out=bytearray()
    for y in range(h):
        for x in range(w):
            v=struct.unpack_from('<H',b,y*pitch+x*2)[0]; out.extend((((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31))
    path=pathlib.Path('build-snes-host') / (tag+'-'+str(frame)+'.ppm'); path.write_bytes(('P6\n%d %d\n255\n'%(w,h)).encode()+out)
@SAMPLE
def sample(l,r): pass
@BATCH
def batch(p,n):
    global total,energy,peak,window_frames
    total+=n
    if 3180<=frame<3420:
        window_frames += n
        chunk=C.string_at(p,n*4); digest.update(chunk); capture.extend(chunk)
        for i in range(n*2):
            v=p[i]; energy+=v*v; peak=max(peak,abs(v))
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
class Geometry(C.Structure): _fields_=[('bw',C.c_uint),('bh',C.c_uint),('mw',C.c_uint),('mh',C.c_uint),('aspect',C.c_float)]
class Timing(C.Structure): _fields_=[('fps',C.c_double),('rate',C.c_double)]
class AV(C.Structure): _fields_=[('geometry',Geometry),('timing',Timing)]
class Info(C.Structure): _fields_=[('name',C.c_char_p),('version',C.c_char_p),('ext',C.c_char_p),('full',C.c_bool),('extract',C.c_bool)]
av=AV(); info=Info(); lib.retro_get_system_av_info(C.byref(av)); lib.retro_get_system_info(C.byref(info))
lib.retro_get_memory_size.argtypes=[C.c_uint]; lib.retro_get_memory_size.restype=C.c_size_t
print('reported', info.name.decode(), 'fps',av.timing.fps,'sample_rate',av.timing.rate,'geometry',av.geometry.bw,av.geometry.bh,'max',av.geometry.mw,av.geometry.mh,'sram',lib.retro_get_memory_size(0))
for frame in range(3451):
    # Fresh RAM; select New Game, medium text, stereo; move down in color menu,
    # confirm; then move right and select two letters in name entry.
    presses=((900,3),(1200,8),(1500,8),(1800,8),(2100,8),(2400,5),(2550,8),(3200,7),(3240,8),(3300,7),(3340,8))
    pressed=next((button for start,button in presses if start<=frame<start+6 and not (tag.endswith("control") and start>=3300)),-1)
    lib.retro_run()
(pathlib.Path('build-snes-host')/(tag+'-name.pcm')).write_bytes(capture)
print('core',tag,'total_frames',total,'window_frames',window_frames,'window_rms',round(math.sqrt(energy/(window_frames*2)),2),'peak',peak,'pcm_sha256',digest.hexdigest(),'format',rgbfmt)
lib.retro_unload_game(); lib.retro_deinit()

