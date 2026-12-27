"""Compare time-varying areas at the exact same eye and lighting against a still room."""
from pathlib import Path
import sys,subprocess
from PIL import Image
import numpy as np
from export import ROOT

out=ROOT/'build/motion'
out.mkdir(parents=True,exist_ok=True)
views=['green','swim','school']
subprocess.run([sys.executable,'tools/visual/preview.py','--ipa','--width','1600','--seconds','2',
                '--smooth','--out',str(out),'--view',*views],check=True,cwd=ROOT)
for name in views:
    path=name+'-b10-smooth.png'
    with Image.open(ROOT/'proof'/path) as a, Image.open(out/path) as b:
        diff=abs(np.asarray(a,dtype=int)-np.asarray(b,dtype=int)).max(2)
    def ratio(y0,y1):
        return (diff[y0:y1]>5).mean()
    top,bottom=ratio(0,370),ratio(680,900)
    print(f'{name}: changed pixels (delta > 5), upper {top:.2%}, lower {bottom:.2%}')
    if name=='green':assert top>.01 and bottom>.001
    if name=='swim':assert bottom>.10
    if name=='school':assert (diff>5).mean()<.0001
