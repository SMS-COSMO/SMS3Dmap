"""Off-screen ES 3.0 test support for Windows."""
import ctypes as c
import os
from pathlib import Path

angle=next(Path(os.environ['ProgramFiles(x86)']).glob('Microsoft/Edge/Application/*/libEGL.dll')).parent
dll_dir=os.add_dll_directory(str(angle))
egl=c.WinDLL(str(angle/'libEGL.dll'))
gl=c.WinDLL(str(angle/'libGLESv2.dll'))
P=c.c_void_p
I=c.c_int
T=c.c_char_p
F=c.c_float
def fn(lib,name,out,*params):
    f=getattr(lib,name)
    f.argtypes=params
    f.restype=out
    return f
def ints(*values):return (I*len(values))(*values)
def ok(v):
    if not v:raise RuntimeError(hex(egl.eglGetError()))
    return v
def checked():
    err=gl.glGetError()
    if err:raise RuntimeError('GL '+hex(err))
def initialize(W,H,samples=0):
    global display,ctx,surf
    display=ok(fn(egl,'eglGetDisplay',P,P)(None))
    ok(fn(egl,'eglInitialize',I,P,P,P)(display,None,None))
    config=P()
    n=I()
    ok(fn(egl,'eglChooseConfig',I,P,P,P,I,P)(display,ints(0x3033,1,0x3040,0x40,0x3025,24,0x3024,8,0x3023,8,0x3022,8,0x3032,int(samples>0),0x3031,samples,0x3038),c.byref(config),1,c.byref(n)))
    assert n.value
    surf=ok(fn(egl,'eglCreatePbufferSurface',P,P,P,P)(display,config,ints(0x3057,W,0x3056,H,0x3038)))
    ctx=ok(fn(egl,'eglCreateContext',P,P,P,P,P)(display,config,None,ints(0x3098,3,0x3038)))
    ok(fn(egl,'eglMakeCurrent',I,P,P,P,P)(display,surf,surf,ctx))
    actual=I()
    gl.glGetIntegerv(0x80A9,c.byref(actual))
    assert actual.value==samples,(actual.value,samples)
    print('multisamples',actual.value)
    print(fn(gl,'glGetString',T,I)(0x1F02),gl.glGetString(0x1F01))
source=fn(gl,'glShaderSource',None,I,I,P,P)
def check(kind,obj,prop):
    status=I()
    fn(gl,'glGet'+kind+'iv',None,I,I,P)(obj,prop,c.byref(status))
    if status.value!=1:
        log=c.create_string_buffer(8192)
        fn(gl,'glGet'+kind+'InfoLog',None,I,I,P,P)(obj,len(log),None,log)
        raise RuntimeError(log.value)
