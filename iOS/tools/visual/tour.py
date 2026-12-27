"""Offline camera rails for the map renderer. Renders every frame in 3D without interpolation of stills."""
from pathlib import Path
import subprocess
import numpy as np

# Start/finish poses: position, look-at point, vertical angle. Daylight is the same uniform as the app.
SHOTS=[
 ('ridge', (266,-2,157), (319,-31,108), 48, 1.,1.),
 ('dorm3', (359,-9.5,15), (346,-12,-50), 60,1.,1.),
 ('far', (185,-14,73), (330,-7,-53), 48,1.,1.),
 ('woods', (290,-51.55,123.5), (309,-47,134), 60,1.,1.),
 ('grass', (298,-51.97,144), (313,-49.32,135), 60,1.,1.),
 ('chair', (364.61,-29.4,91.42), (356,-29.22,91.5), 65,1.,1.),
 ('suite', (445.46,-31.24,-.39), (446.41,-31,3.24), 70,1.,1.),
 ('reading', (270,-42.87,90.84), (295,-41.9,91.5), 65,.79,.61),
 ('hall', (289.5,-48.1,150), (289.5,-43,97), 47,.78,.05)
]
def render(path,views,draw,width,height):
    fps=30
    frames=3*fps
    assert width%2==height%2==0
    path=Path(path)
    path.parent.mkdir(parents=True,exist_ok=True)
    proc=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','rawvideo',
        '-pixel_format','rgba','-video_size',f'{width}x{height}','-framerate',str(fps),'-i','pipe:0',
        '-vf','vflip,scale=out_color_matrix=bt709','-an','-c:v','libx264','-preset','fast','-crf','16',
        '-pix_fmt','yuv420p','-colorspace','bt709','-color_trc','bt709','-color_primaries','bt709',
        '-movflags','+faststart',str(path)],stdin=subprocess.PIPE)
    try:
        for i,(name,eye,target,fov,light0,light1) in enumerate(SHOTS):
            start,look,angle=views[name]
            print('shot',i+1,name,flush=True)
            for frame in range(frames):
                t=frame/(frames-1)
                def lerp(a,b):
                    u=t*.65+.35*t*t*(3.-2.*t)
                    return (1.-u)*np.array(a)+u*np.array(b)
                pixels=draw(lerp(start,eye),lerp(look,target),lerp(angle,fov),
                    (i*frames+frame)/fps,lerp(light0,light1))
                proc.stdin.write(pixels)
    finally:
        proc.stdin.close()
        result=proc.wait()
    if result:raise RuntimeError('ffmpeg failed: '+str(result))
    print(f'{path} {len(SHOTS)*frames} frames, {width} x {height}, {fps} fps')
