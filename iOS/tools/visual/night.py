"""Local light field. Coarse samples stay fixed to paths, room ceilings and windows."""
import numpy as np
from scipy.ndimage import gaussian_filter,label,find_objects
import zlib
from export import WORK,ROOT

def bake_night():
    ids=np.fromfile(WORK/'volume.bin',dtype='u1').reshape(128,400,608)[:80]
    def reduce(mask):
        return mask.reshape(40,2,200,2,304,2).mean(axis=(1,3,5),dtype=np.float32)
    windows=reduce(np.isin(ids,[7,4,46]))
    lit=gaussian_filter(windows,(.78,.95,.95))*2.7
    lit+=gaussian_filter(reduce(ids==20),(.86,1.22,1.22))*.84
    lamps=np.zeros_like(lit)
    def add(x,y,z,power):
        lamps[round((y+62)/2),round((z+127)/2),round((x-1)/2)]+=power
    groups,n=label(ids[14]==1)
    for zs,xs in find_objects(groups):
        w=xs.stop-xs.start
        d=zs.stop-zs.start
        x=(xs.stop+xs.start)/2
        z=(zs.stop+zs.start)/2-128
        if max(w,d)<=4 and min(w,d)>=2 and ids[12,int(z+128),int(x)]!=0:
            add(x,-49,z,1.15)
    for x in [277,301]:
        for z in [170,182,194,202]:add(x,-50,z,1.4)
        add(x,-44,201,1.35)
    for x in [263,271,281,297,307,315]:
        add(x,-50,249,1.)
    for z in [114,128,142,156,210,224,238]:
        for x in [270,308]:
            add(x,-50,z,1.25)
    for x in [281,289,297]:
        add(x,-48,189,1.2)
        add(x,-49,176,1.1)
    for x in [281,297]:
        for z in [217,233,255]:add(x,-52,z,.54)
    for x in [279,299]:
        for z in [119,141,159]:add(x,-52,z,.42)
    add(289,-34,197,1.1)
    for x in (261,268,279,300,311,318):
        add(x,-50,98,.72)
        add(x,-41,97,.48)
    for x in (275,303):
        for z in (110,127):add(x,-49,z,1.1)
    for x in (262,317):
        for z in (124,133,147,154,163,172):
            add(x,-51,z,.63)
            add(x,-44,z,.34)
    for x in (266,273,306,313):
        add(x,-50,253,1.05)
    add(289,-39,97,.9)
    for x in (86,99,112,125,136):
        for z in (212,223,233):
            add(x,-48,z,.66)
            add(x,-40,z,.89)
    for x in (423,431,440,450):
        for z in (79,87,95):add(x,-49,z,.55)
    for x in range(264,319,7):add(x,-42,91,.59)
    for z in range(9,142,12):add(158,-48,z,.84)
    for z in (1,22,43):add(52+(z-22)*.25,-46,z,1.21)
    for x,z,w,d,h in np.loadtxt(WORK/'classrooms.txt',dtype=int,ndmin=2):
        add(x+w/2,h-50,z+d/2,.72)
    lit+=gaussian_filter(lamps,(1.4,1.34,1.34))*20
    lit+=gaussian_filter(lamps,(1.4,2.85,2.85))*66
    out=(np.clip(lit,0.,1.)*255+.5).astype('u1')
    (ROOT/'Resources/textures/campus/night.z').write_bytes(zlib.compress(out.tobytes(),8))
if __name__=='__main__':bake_night()
