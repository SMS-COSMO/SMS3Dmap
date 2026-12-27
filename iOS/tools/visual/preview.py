"""Draw exported campus faces on ANGLE with the app shaders. No postprocessing or UI."""
import argparse
import ctypes as c
import io
import json
import math
import struct
from pathlib import Path
import zipfile
import zlib

import numpy as np
from PIL import Image
from export import WORK,ROOT

VIEWS={
    'north':((290,-7,-17),(335,-6,-73),61),
    'high':((222,17,176),(303,-34,73),54),
    'ridge':((258,1,161),(322,-31,116),49),
    'woods':((285,-51.58,121),(305,-48.3,137),65),
    'far':((178,-14,77),(328,-6,-57),48),
    'dining':((426.2,-51.26,89.68),(446,-50.58,79),65),
    'chair':((364.53,-29.63,91.1),(360.2,-30.05,94.17),70),
    'bed':((445.3,-31.19,1.68),(442.15,-31.52,-.78),70),
    'grass':((294,-52.22,145),(313,-49.94,137),64),
    'arena':((92,-49.7,220),(114,-47.5,233),68),
    'sport':((114,-44,154),(111,-37,208),61),
    'swim':((47,-49.8,55.8),(32,-50.6,14),59),
    'lanes':((50,-45,52),(28,-52,12),64),
    'reading':((264,-42.8,90.74),(300,-42,91.1),71),
    'stack':((315,-42.6,91.3),(287,-42.5,90.9),68),
    'desk':((357,-29.3,94.3),(364,-29.2,88.8),77),
    'class':((364.8,-29.3,94.6),(357.5,-29.0,89),75),
    'dorm':((445,-20,49),(464,-9,2),61),
    'dorm2':((500,-26,140),(514,-19,97),64),
    'dorm3':((367,-11,10),(360,-11,-50),65),
    'eastgate':((577,-48,103),(470,-39,95),60),
    'library2':((233,-42.9,91),(252,-42,89),70),
    'field2':((116,-48,139),(167,-40,79),55),
    'green':((282,-51.4,142),(267,-49,159),68),
    'east2':((426,-45,172),(365,-38,152),63),
    'west2':((169,-47,118),(198,-38,69),64),
    'food':((449,-51.28,93),(431,-50,80),67),
    'suite':((445.27,-31.28,-1.79),(445.27,-31.37,3),75),
    'bunk':((445.22,-31.37,1.96),(445.3,-31.35,-2.53),77),
    'library3':((275.6,-42.99,91.1),(270.5,-42.5,88.59),74),
    'school':((364.6,-29.21,91.4),(356.1,-29.14,91.4),67),
    'arcade':((264.6,-50.7,157),(260,-47,128),69),
    'arch':((289.5,-48.5,137),(289.5,-45,96),53),
    'study':((303,-47.5,123),(259,-40,152),53),
    'tower':((311,-43,246),(280,-39,196),53),
    'cross':((304,-50,155),(290,-45,189),62),
    'pier':((274,-50,208),(290,-46,194),65),
    'entry':((277,-50.2,262),(269,-49.7,249),55),
    'bay':((271,-50.8,140),(259,-47,154),66),
    'stair':((277,-50.6,118),(266,-47,111),66),
    'doors':((259,-50.8,150),(255,-50,154),82),
    'all':((276,-47,236),(295,-41.5,193),60),
    'lawn':((289.5,-49.75,147),(289.5,-43,97),50),
    'hall':((289.5,-49.7,157),(289.5,-43,97),49),
    'gate':((289,-51.38,268),(289,-51.38,118),80),
    'axis':((289,-47,253),(288,-38,103),58),
    'garden':((289,-50,154),(271,-39,110),64),
    'court':((284,-43,110),(210,-34,123),58),
    'south':((308,-19,266),(267,-37,130),56),
    'east':((410,-34,233),(288,-37,115),58),
    'skyline':((215,20,268),(270,-33,125),62),
    'west':((173,-47,194),(228,-38,137),58),
    'field':((111,-49,78),(170,-34,70),64),
    'walk':((287,-51.38,182),(289,-46,105),72),
    'center':((289,-51.38,103),(220,-43,105),67),
    'pool':((45,-50.38,55),(71,-51,44),70),
    'gym':((110,-50.38,206),(114,-49,235),72),
    'library':((254,-43.38,86),(286,-41,90),74),
    'terrace':((263,-32,122),(320,-38,166),60),
    'courtview':((285,-39,152),(310,-41,102),65),
    'passage':((284,-51.38,170),(275,-48,111),64),
    'badge':((282,-37,219),(290,-34,195),58),
    'porch':((309,-48,222),(272,-40,195),63),
    'avenue':((288,-50,219),(290,-45,188),66),
    'main':((288,-42,236),(288,-40,168),58),
    'quad':((290,-39,160),(275,-44,94),65),
}
parser=argparse.ArgumentParser()
parser.add_argument('--width',type=int,default=960)
parser.add_argument('--view',nargs='+',choices=VIEWS,default=list(VIEWS))
parser.add_argument('--baseline',action='store_true')
parser.add_argument('--ipa',action='store_true')
parser.add_argument('--smooth',action='store_true')
parser.add_argument('--seconds',type=float,default=0.)
parser.add_argument('--film',type=Path)
parser.add_argument('--light',type=float,default=1)
parser.add_argument('--out',type=Path,default=WORK/'frames')
args=parser.parse_args()
W=args.width
H=round(W*9/16)
args.out.mkdir(parents=True,exist_ok=True)
base=False
arch=True
src=ROOT.parent/'CampusLab' if args.baseline else ROOT
buildid=9 if args.baseline else 10
prefix='Payload/SMS3Dmap.app/MapData/'
bundle=zipfile.ZipFile(src/'build'/f'SMS3Dmap-B{buildid}-unsigned.ipa') if args.ipa else None

def asset(name):
    return bundle.read(prefix+name) if bundle else (src/'Resources'/name).read_bytes()

from angle import fn,initialize,source,gl,T,I,P,F,check,checked
initialize(W,H,4 if args.smooth else 0)
def program(name):
    p=gl.glCreateProgram()
    for ext,kind in [('vert',0x8B31),('frag',0x8B30)]:
        shader=gl.glCreateShader(kind)
        text=T(asset(f'shaders/{name}.{ext}'))
        source(shader,1,c.byref(text),None)
        gl.glCompileShader(shader)
        check('Shader',shader,0x8B81)
        gl.glAttachShader(p,shader)
        gl.glDeleteShader(shader)
    gl.glLinkProgram(p)
    check('Program',p,0x8B82)
    return p
def loc(p,name):
    value=fn(gl,'glGetUniformLocation',I,I,T)(p,name.encode())
    if value<0:raise RuntimeError('unused uniform '+name)
    return value
def newobj(kind):
    i=I()
    fn(gl,'glGen'+kind,None,I,P)(1,c.byref(i))
    return i.value
arr=0x8C1A
tex=0xDE1
def texture(slot,target,mini,mag,wrap):
    gl.glActiveTexture(0x84C0+slot)
    gl.glBindTexture(target,newobj('Textures'))
    for key,value in [(0x2801,mini),(0x2800,mag),(0x2802,wrap),(0x2803,wrap)]:
        gl.glTexParameteri(target,key,value)

upload=fn(gl,'glTexImage3D',None,*([I]*9),P)
def rgba(name):
    with Image.open(io.BytesIO(asset(name))) as im:return im.convert('RGBA').tobytes()
face=program('3DFace')
blocks=json.loads((WORK/'blocks.json').read_text('utf8'))[1:]
texture(0,arr,0x2703,0x2600,0x812F)
upload(arr,0,0x8058,96,16,len(blocks),0,0x1908,0x1401,b''.join(rgba(f'textures/block/{cn}.png') for _,cn in blocks))
gl.glGenerateMipmap(arr)
gl.glUseProgram(face)
gl.glUniform1i(loc(face,'textureSampler'),0)
checked()
if not base:
    sky=program('CampusSky')
    texture(1,arr,0x2703,0x2601,0x2901)
    if b'GL_EXT_texture_filter_anisotropic' in gl.glGetString(0x1F03):
        fn(gl,'glTexParameterf',None,I,I,F)(arr,0x84FE,4.)
    mats=['red_brick','pavement_02','concrete_wall_007','leafy_grass','brick_normal','paving_normal','tree_bark_03']
    mats.extend(['wood_table','grass_path_3'])
    upload(arr,0,0x8058,1024,1024,len(mats),0,0x1908,0x1401,b''.join(rgba(f'textures/campus/{key}.jpg') for key in mats))
    gl.glGenerateMipmap(arr)
    gl.glUniform1i(loc(face,'materials'),1)
    texture(2,tex,0x2601,0x2601,0x812F)
    gl.glTexParameteri(tex,0x884C,0x884E)
    gl.glTexParameteri(tex,0x884D,0x0203)
    raw=zlib.decompress(asset('textures/campus/sun.z'))
    assert len(raw)==3600*2560*2
    fn(gl,'glTexImage2D',None,*([I]*8),P)(tex,0,0x81A5,3600,2560,0,0x1902,0x1403,raw)
    gl.glUniform1i(loc(face,'sunMap'),2)
    texture(3,arr,0x2601,0x2601,0x812F)
    raw=zlib.decompress(asset('textures/campus/ambient.z'))
    assert len(raw)==608*400*80
    upload(arr,0,0x8229,608,400,80,0,0x1903,0x1401,raw)
    gl.glUniform1i(loc(face,'ambientMap'),3)
    texture(4,tex,0x2703,0x2601,0x812F)
    gl.glTexImage2D(tex,0,0x8058,500,500,0,0x1908,0x1401,rgba('textures/campus/emblem.png'))
    gl.glGenerateMipmap(tex)
    fn(gl,'glUniform1f',None,I,F)(loc(face,'treeLimit'),148. if args.baseline else 240.)
    seal=program('CampusSeal')
    gl.glUseProgram(seal)
    gl.glUniform1i(loc(seal,'emblem'),4)
    gl.glUseProgram(face)
    texture(6,tex,0x2601,0x2601,0x2901)
    gl.glTexParameteri(tex,0x2803,0x812F)
    assert asset('textures/campus/sky.hdr')==(ROOT/'Resources/textures/campus/sky.hdr').read_bytes()
    hdr=(WORK/'sky.f32').read_bytes()
    assert len(hdr)==2048*1024*3*4
    gl.glTexImage2D(tex,0,0x8C3D,2048,1024,0,0x1907,0x1406,hdr)
    gl.glUniform1i(loc(face,'skyLight'),6)
    texture(7,arr,0x2601,0x2601,0x812F)
    lamps=zlib.decompress(asset('textures/campus/night.z'))
    assert len(lamps)==304*200*40
    upload(arr,0,0x8229,304,200,40,0,0x1903,0x1401,lamps)
    gl.glUniform1i(loc(face,'nightMap'),7)
    gl.glUseProgram(sky)
    gl.glUniform1i(loc(sky,'skyLight'),6)
    checked()
    grove=program('CampusGrove')
    gl.glUseProgram(grove)
    texture(5,tex,0x2703,0x2601,0x812F)
    texsize=256 if args.baseline else 512
    gl.glTexImage2D(tex,0,0x8058,texsize,texsize,0,0x1908,0x1401,asset('textures/campus/foliage.bin'))
    gl.glGenerateMipmap(tex)
    gl.glUniform1i(loc(grove,'foliage'),5)
    gl.glUniform1i(loc(grove,'sunMap'),2)
    gl.glUniform1i(loc(grove,'nightMap'),7)
    fn(gl,'glUniform1f',None,I,F)(loc(grove,'range'),148. if args.baseline else 240.)
    if not args.baseline:gl.glUniform1f(loc(grove,'switchRange'),112.)
    grove_vao=newobj('VertexArrays')
    gl.glBindVertexArray(grove_vao)
    gl.glBindBuffer(0x8892,newobj('Buffers'))
    trees=asset('textures/campus/grove.bin')
    if not args.baseline:trees+=asset('textures/campus/crowns.bin')
    fn(gl,'glBufferData',None,I,c.c_ssize_t,P,I)(0x8892,len(trees),trees,0x88E4)
    fn(gl,'glVertexAttribPointer',None,I,I,I,I,I,P)(0,4,0x1406,0,16,None)
    gl.glEnableVertexAttribArray(0)
    gl.glVertexAttribDivisor(0,1)
    checked()
    if arch:
        grass=program('CampusGrass')
        gl.glUseProgram(grass)
        texture(10,tex,0x2601,0x2601,0x812F)
        lawn=asset('textures/campus/meadow.bin')
        assert len(lawn)==608*400*2
        gl.glTexImage2D(tex,0,0x822B,608,400,0,0x8227,0x1401,lawn)
        gl.glUniform1i(loc(grass,'meadow'),10)
        gl.glUniform1i(loc(grass,'sunMap'),2)
if arch:
    gl.glUseProgram(face)
    texture(8,tex,0x2600,0x2600,0x812F)
    cut=asset('textures/campus/facades.rg')
    assert len(cut)==608*400*16
    gl.glTexImage2D(tex,0,0x8D70,608,400,0,0x8D99,0x1405,cut)
    gl.glUniform1i(loc(face,'replaced'),8)
    model=program('CampusArchitecture')
    gl.glUseProgram(model)
    if not args.baseline:gl.glUniform1f(loc(model,'horizon'),240.)
    if arch:
        texture(9,tex,0x2601,0x2601,0x812F)
        field=zlib.decompress(asset('textures/campus/contact.z'))
        assert len(field)==2048**2
        gl.glTexImage2D(tex,0,0x8229,2048,2048,0,0x1903,0x1401,field)
        gl.glUniform1i(loc(model,'contacts'),9)
        gl.glUniform1i(loc(model,'emblem'),4)
    for key,slot in [('materials',1),('sunMap',2),('ambientMap',3),('skyLight',6),('nightMap',7)]:
        gl.glUniform1i(loc(model,key),slot)
    model_vao=newobj('VertexArrays')
    gl.glBindVertexArray(model_vao)
    gl.glBindBuffer(0x8892,newobj('Buffers'))
    packed=asset('textures/campus/facades.bin')
    size,groups=struct.unpack_from('<II',packed)
    sectors=[struct.unpack_from('<I6f',packed,8+i*28) for i in range(groups)]
    mesh=zlib.decompress(packed[8+groups*28:])
    assert len(mesh)==size==16*sum(s[0]&0x3fffffff for s in sectors)
    fn(gl,'glBufferData',None,I,c.c_ssize_t,P,I)(0x8892,len(mesh),mesh,0x88E4)
    for i,(dim,kind,norm,off) in enumerate([(3,0x1403,0,0),(2,0x1401,0,6),(4,0x1400,1,8),(2,0x140B,0,12)]):
        fn(gl,'glVertexAttribPointer',None,I,I,I,I,I,P)(i,dim,kind,norm,16,off)
        gl.glEnableVertexAttribArray(i)
    checked()
if not args.baseline:
    joinery=program("Joinery")
    gl.glUseProgram(joinery)
    gl.glUniform1i(loc(joinery,'materials'),1)
    parts=asset('textures/campus/joinery.bin')
    size,ng=struct.unpack_from('<II',parts)
    partlist=[struct.unpack_from('<I6f',parts,8+i*28) for i in range(ng)]
    template=8+ng*28
    recordbase=template+132*6
    assert recordbase+size==len(parts)
    joinery_vao=newobj('VertexArrays')
    gl.glBindVertexArray(joinery_vao)
    partvbo=newobj('Buffers')
    gl.glBindBuffer(0x8892,partvbo)
    gl.glBufferData(0x8892,len(parts),parts,0x88E4)
    for i in range(2):
        gl.glVertexAttribPointer(i,3,0x1400,0,6,template+3*i)
        gl.glEnableVertexAttribArray(i)
        gl.glEnableVertexAttribArray(i+2)
        gl.glVertexAttribDivisor(i+2,1)
    checked()
def matrix(eye,target,fovy):
    d=np.array(target)-np.array(eye)
    d=d/np.linalg.norm(d)
    r=np.cross(d,[0,1,0])
    r/=np.linalg.norm(r)
    u=np.cross(r,d)
    view=np.eye(4)
    view[:3,:3]=[r,u,-d]
    view[:3,3]=-view[:3,:3]@eye
    a=1/math.tan(math.radians(fovy)/2)
    far=math.hypot(16*math.hypot(16,1),max(abs(eye[1]+63),abs(eye[1]-65)))
    if not args.baseline:far=max(far,535.)
    near=.1
    proj=np.array([[a*H/W,0,0,0],[0,a,0,0],[0,0,(far+near)/(near-far),2*far*near/(near-far)],[0,0,-1,0]])
    return np.ascontiguousarray((proj@view).T,dtype='f')
fn(gl,'glClearColor',None,F,F,F,F)(.941*args.light,args.light,args.light,1)
gl.glViewport(0,0,W,H)
face_vao=newobj('VertexArrays')
gl.glBindVertexArray(face_vao)
facevbo=newobj('Buffers')
gl.glBindBuffer(0x8892,facevbo)
for idx,(dim,kind,offset) in enumerate([(3,0x1404,0),(2,0x1403,12),(1,0x1403,16),(1,0x1401,18),(1,0x1401,19)]):
    fn(gl,'glVertexAttribIPointer',None,I,I,I,I,P)(idx,dim,kind,20,offset)
    gl.glEnableVertexAttribArray(idx)
    gl.glVertexAttribDivisor(idx,1)
layers=[]
for idx in range(3):
    data=np.fromfile(WORK/f'pass{idx}.bin',dtype=np.dtype([('pos','<i4',(3,)),('dim','<u2',(2,)),('id','<u2'),('sv','u1'),('side','u1')]))
    if idx==1 and not args.baseline:data=data[~np.isin(data['id'],[21,22,23,44])]
    chunks=(data['pos'][:,[0,2]]-(data['side'][:,None]==[5,3]))//256
    layers.append((data,chunks))
def uniforms(p,mvp,eye):
    gl.glUseProgram(p)
    if p in (grass,grove,model):
        fn(gl,'glUniform1f',None,I,F)(loc(p,'breeze'),args.seconds)
    fn(gl,'glUniformMatrix4fv',None,I,I,I,P)(loc(p,'MVP'),1,0,mvp.ctypes.data)
    if not base:
        fn(gl,'glUniform3f',None,I,F,F,F)(loc(p,'eye'),*eye)
        fn(gl,'glUniform1f',None,I,F)(loc(p,'day'),args.light)
cached_chunk=None
cached_layers=[]
def draw(eye,target,fovy,seconds,light):
    global cached_chunk,cached_layers
    args.seconds=float(seconds)
    args.light=float(light)
    chunk=tuple(np.floor(np.array(eye)[[0,2]]/16))
    if chunk!=cached_chunk:
        cached_layers=[data[np.sum((chunks-chunk)**2,axis=1)<=225] for data,chunks in layers]
        cached_chunk=chunk
    mvp=matrix(eye,target,fovy)
    gl.glClear(0x4100)
    if not base:
        gl.glBindVertexArray(0)
        gl.glDisable(0xB44)
        gl.glDisable(0xB71)
        gl.glDisable(0xBE2)
        gl.glDepthMask(0)
        uniforms(sky,mvp,eye)
        gl.glDrawArrays(4,0,3)
        gl.glDepthMask(1)
        gl.glBindVertexArray(face_vao)
        checked()
    uniforms(face,mvp,eye)
    gl.glEnable(0xB71)
    gl.glEnable(0xBE2)
    gl.glBlendFunc(0x302,0x303)
    for mode,(data,chunks) in enumerate(layers):
        if mode==2 and not base:
            if arch:
                gl.glBindVertexArray(model_vao)
                uniforms(model,mvp,eye)
                first=0
                for num,*bounds in sectors:
                    count=num&0x3fffffff
                    gap=[max(a-v,v-b,0.) for a,b,v in zip(bounds[:3],bounds[3:],eye)]
                    sq=gap[0]**2+gap[2]**2
                    if (not num>>31 or (gap[1]<=6 and sq<=784)) and (num&0x40000000 or sq<=264**2):
                        gl.glDrawArrays(4,first,count)
                    first+=count
            if not args.baseline:
                uniforms(joinery,mvp,eye)
                gl.glBindVertexArray(joinery_vao)
                gl.glBindBuffer(0x8892,partvbo)
                first=0
                for count,*bounds in partlist:
                    gap=[max(a-v,v-b,0.) for a,b,v in zip(bounds[:3],bounds[3:],eye)]
                    common=bounds[1]<-39
                    if gap[1]<(7 if common else 3.25) and gap[0]**2+gap[2]**2<=(61 if common else 22)**2:
                        for i in range(2):
                            gl.glVertexAttribPointer(i+2,4,0x1403,0,16,recordbase+first*16+i*8)
                        gl.glDrawArraysInstanced(4,0,132,count)
                    first+=count
                gl.glBindBuffer(0x8892,facevbo)
                checked()
            if (eye[0]-289.5)**2+(eye[2]-197.)**2<240**2:
                gl.glBindVertexArray(0)
                uniforms(seal,mvp,eye)
                gl.glDrawArraysInstanced(4,0,96*6,7)
            if arch:
                gl.glBindVertexArray(0)
                uniforms(grass,mvp,eye)
                gl.glDrawArraysInstanced(4,0,9*26,32*32)
            gl.glBindVertexArray(grove_vao)
            uniforms(grove,mvp,eye)
            gl.glDrawArraysInstanced(5,0,4,len(trees)//16)
            gl.glBindVertexArray(face_vao)
            gl.glUseProgram(face)
            checked()
        gl.glUniform1i(loc(face,'mode'),mode)
        (gl.glEnable if not mode else gl.glDisable)(0xB44)
        gl.glDepthMask(int(mode!=2))
        visible=cached_layers[mode]
        fn(gl,'glBufferData',None,I,c.c_ssize_t,P,I)(0x8892,visible.nbytes,visible.ctypes.data,0x88E0)
        gl.glDrawArraysInstanced(6,0,4,len(visible))
        checked()
    gl.glDepthMask(1)
    pixels=c.create_string_buffer(W*H*4)
    fn(gl,'glReadPixels',None,*([I]*6),P)(0,0,W,H,0x1908,0x1401,pixels)
    checked()
    return pixels.raw
if args.film:
    from tour import render
    render(args.film,VIEWS,draw,W,H)
else:
    for name in args.view:
        pixels=draw(*VIEWS[name],args.seconds,args.light)
        path=args.out/(name+f'-b{buildid}'+('-smooth' if args.smooth else '')+'.png')
        Image.frombytes('RGB',(W,H),pixels,'raw','RGBX',0,-1).save(path)
        print(path.name)
