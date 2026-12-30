import ctypes as c,pathlib,sys,hashlib
root=pathlib.Path.cwd();lib=c.CDLL(str(pathlib.Path(sys.argv[2]).resolve()))
E=c.CFUNCTYPE(c.c_bool,c.c_uint,c.c_void_p);V=c.CFUNCTYPE(None,c.c_void_p,c.c_uint,c.c_uint,c.c_size_t);S=c.CFUNCTYPE(None,c.c_int16,c.c_int16);B=c.CFUNCTYPE(c.c_size_t,c.POINTER(c.c_int16),c.c_size_t);P=c.CFUNCTYPE(None);I=c.CFUNCTYPE(c.c_int16,c.c_uint,c.c_uint,c.c_uint,c.c_uint)
h=hashlib.sha256()
@E
def env(cmd,p):return cmd==10 and c.cast(p,c.POINTER(c.c_int))[0]==2
@V
def video(p,w,ht,pitch):
 if p:h.update(c.string_at(p,pitch*ht))
@S
def sample(l,r):pass
@B
def batch(p,n):return n
@P
def poll():pass
@I
def inp(port,device,index,id):return 0
for name,cb in [('retro_set_environment',env),('retro_set_video_refresh',video),('retro_set_audio_sample',sample),('retro_set_audio_sample_batch',batch),('retro_set_input_poll',poll),('retro_set_input_state',inp)]:getattr(lib,name)(cb)
class Game(c.Structure):_fields_=[('path',c.c_char_p),('data',c.c_void_p),('size',c.c_size_t),('meta',c.c_char_p)]
p=pathlib.Path(sys.argv[3]).resolve();raw=p.read_bytes();rom=c.create_string_buffer(raw);g=Game(str(p).encode(),c.cast(rom,c.c_void_p),len(raw),None)
lib.retro_init();lib.retro_load_game.restype=c.c_bool;assert lib.retro_load_game(c.byref(g));lib.retro_serialize_size.restype=c.c_size_t;n=lib.retro_serialize_size();v=c.create_string_buffer(n)
lib.retro_serialize.argtypes=[c.c_void_p,c.c_size_t];lib.retro_serialize.restype=c.c_bool;lib.retro_unserialize.argtypes=[c.c_void_p,c.c_size_t];lib.retro_unserialize.restype=c.c_bool
f=root/'build-snes-host/state-roundtrip-test.dat'
if sys.argv[1]=='save':
 for i in range(240):lib.retro_run()
 assert lib.retro_serialize(v,n);f.write_bytes(v.raw)
else:
 data=f.read_bytes();assert len(data)==n;c.memmove(v,data,n);assert lib.retro_unserialize(v,n)
h=hashlib.sha256()
for i in range(120):lib.retro_run()
print(sys.argv[1],n,h.hexdigest());lib.retro_unload_game();lib.retro_deinit()
