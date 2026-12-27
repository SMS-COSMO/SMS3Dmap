"""Generate static sunlight and a low-frequency sky/ambient visibility field for the shipping campus."""
from pathlib import Path
import os
import subprocess
import time
import zlib
import numpy as np
from scipy.ndimage import uniform_filter
from export import WORK,ROOT

OUT=ROOT/'Resources/textures/campus'

def bake():
    OUT.mkdir(parents=True,exist_ok=True)
    setup=(WORK/'compile.bat').read_text('mbcs').splitlines()[1]
    (WORK/'sun.bat').write_text('@echo off\n'+setup+'\n'+
        r'cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 tools\visual\sun.cpp /Fobuild\visual\sun.obj /Febuild\visual\sun.exe',encoding='mbcs')
    subprocess.run(['cmd.exe','/d','/c',r'build\visual\sun.bat'],cwd=ROOT,check=True)
    for attempt in range(8):
        try:
            subprocess.run([WORK/'sun.exe'],cwd=WORK,check=True)
            break
        except PermissionError:
            if attempt==7:raise
            time.sleep(1)
    raw=(WORK/'depth.bin').read_bytes()
    assert len(raw)==3600*2560*2
    (OUT/'sun.z').write_bytes(zlib.compress(raw,8))

    # Ambient visibility at the centres of individual cells, including multi-storey interiors.
    ids=np.fromfile(WORK/'volume.bin',np.uint8).reshape(128,400,608)[:80]
    weights=np.ones(256,dtype=np.float32)
    weights[[0,4,7,13,46]]=0
    weights[[21,22,23,44,59,60,61]]=.37
    solid=weights[ids]
    cut=np.fromfile(OUT/'facades.rg',np.uint8).reshape(400,608,16)
    for y,layer in enumerate(solid):
        layer[(cut[:,:,y//8]&(1<<(y%8)))!=0]=0.
    # Sample triangle surfaces to replace voxel occlusion in the new facades.
    tri=np.fromfile(WORK/'archTriangles.bin',np.float32).reshape(-1,3,3)
    for n in [3,9,23,65,96,152]:
        count=np.max(np.ptp(tri,axis=1),axis=1)
        p=tri[count<=n]
        tri=tri[count>n]
        u,v=np.triu_indices(n+1)
        w=np.array([n-v,u,v-u],np.float32).T/n
        for i in range(0,len(p),512):
            pts=(w@p[i:i+512]).reshape(-1,3)
            x,h,z=np.floor(pts).astype(int).T
            inside=h+63<80
            solid[h[inside]+63,z[inside]+128,x[inside]]=.85
    assert not len(tri)
    sky=np.maximum.accumulate(solid[::-1],axis=0)[::-1]
    dark=.25*uniform_filter(sky,size=(1,7,7),mode='nearest')
    for r,weight in [(3,.40),(7,.24),(15,.24)]:
        # Bias upwards so a flat open plaza receives the full sky.
        near=uniform_filter(solid,size=r,origin=(-(r//2),0,0),mode='nearest')
        dark+=weight*near
    field=np.round(255*np.clip(1.-dark-.28*solid,0.,1.)).astype(np.uint8)
    (OUT/'ambient.z').write_bytes(zlib.compress(field.tobytes(),8))
    for f in sorted(OUT.glob('*.z')):print(f.name,f.stat().st_size)

if __name__=='__main__': bake()

