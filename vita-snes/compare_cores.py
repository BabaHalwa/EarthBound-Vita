import ctypes as C, pathlib, sys, struct, math, hashlib
lib=C.CDLL(str(pathlib.Path(sys.argv[1]).resolve())); rom=pathlib.Path(sys.argv[2]).resolve(); tag=sys.argv[3]
ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p); VIDEO=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t); SAMPLE=C.CFUNCTYPE(None,C.c_int16,C.c_int16); BATCH=C.CFUNCTYPE(C.c_size_t,C.POINTER(C.c_int16),C.c_size_t); POLL=C.CFUNCTYPE(None); INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
frame=0; pressed=0; rgbfmt=0; captured=None; total=0; energy=0; peak=0; window_frames=0; digest=hashlib.sha256()
saveframes={900,1200,1500,1800,2100,2400,2700,3000,3300,3600}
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
    if 3000<=frame<3600:
        window_frames += n
        digest.update(C.string_at(p, n*4))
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
for frame in range(3601):
    # Start at 900, then confirm repeatedly, each separated by 300 frames.
    pressed = (3 if 900<=frame<906 else 8 if any(t<=frame<t+6 for t in (1200,1500,1800,2100,2400,2700,3000,3300)) else -1)
    lib.retro_run()
print('core',tag,'total_frames',total,'window_frames',window_frames,'window_rms',round(math.sqrt(energy/(window_frames*2)),2),'peak',peak,'pcm_sha256',digest.hexdigest(),'format',rgbfmt)
lib.retro_unload_game(); lib.retro_deinit()

