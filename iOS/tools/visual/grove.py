"""Make a deterministic set of leaf clusters and an imposter material from 3D ellipsoids."""
import numpy as np
from scipy.ndimage import binary_erosion,uniform_filter
from export import ROOT, WORK

out=ROOT/'Resources/textures/campus'
rng=np.random.default_rng(4894)

def clusters():
    ids=np.fromfile(WORK/'volume.bin',dtype='u1').reshape(128,400,608)
    mask=np.isin(ids,[21,22,23,44])
    exposed=mask & ~binary_erosion(mask)
    y,z,x=np.nonzero(exposed)
    # Hedges stay close to the original borders. Crowns have a wider, uneven silhouette.
    ground=ids[np.maximum(y-1,0),z,x]
    low=(ground!=0)&~mask[np.maximum(y-1,0),z,x]
    density=uniform_filter(mask.astype('f'),size=(3,5,5))[y,z,x]
    height=np.clip((y-10)/4.,0.,1.)
    r=rng.uniform(.61,1.13,len(x))*(1.+.53*density+.239*height)
    r[low]=rng.uniform(.66,.88,low.sum())
    spread=np.where(low,.21,.78)
    coords=np.stack([x+.5,y-62.5,z-127.5],axis=1)
    coords+=rng.uniform(-1,1,coords.shape)*spread[:,None]
    coords[:,1]+=.16*height
    records=np.column_stack([coords,r]).astype('<f4')
    # Spatial ordering helps mobile tilers reject distant groups early.
    order=np.lexsort((x//16,z//16))
    records[order].tofile(out/'grove.bin')
    # Coarse clusters are built from the same canopy, not the original cubic leaf blocks.
    # The negative radius selects the distant branch in the shared vertex shader.
    key=np.floor(coords/[2.84,2.7,2.84]).astype(int)
    cells,ids,counts=np.unique(key,axis=0,return_inverse=True,return_counts=True)
    ids=ids.ravel()
    centroids=np.column_stack([np.bincount(ids,weights=c)/counts for c in coords.T])
    radius=np.zeros(len(cells))
    np.maximum.at(radius,ids,np.linalg.norm(coords-centroids[ids],axis=1)+r*.89)
    distant=np.column_stack((centroids,-np.minimum(radius,3.58))).astype('<f4')
    distant.tofile(out/'crowns.bin')
    print('distance canopy groups',len(cells))
    print('foliage instances:',len(x))

def foliage():
    # Each elliptical leaf stores opacity, local depth/illumination, and its own pigment variation.
    size=512
    depth=np.full((size,size),-1.)
    tex=np.zeros((size,size,4),dtype=np.uint8)
    # Small sprays of related leaves break the circular silhouette of the cloud.
    sprays=rng.normal(size=(86,3))
    sprays*=rng.uniform(.3,.824,(len(sprays),1))/np.linalg.norm(sprays,axis=1)[:,None]
    for j in range(2440):
        direction=rng.normal(size=3)
        direction/=np.linalg.norm(direction)
        center=direction*rng.uniform(.18,.666) if j<610 else sprays[j%len(sprays)]+direction*rng.uniform(.044,.223)
        cx,cy,cz=center
        rx=rng.uniform(.038,.079)
        ry=rng.uniform(.013,.034)
        phase=np.arctan2(direction[1],direction[0])+rng.uniform(-.57,.57)
        cs,sn=np.cos(phase),np.sin(phase)
        x=int((cx+1.)*size*.5)
        y=int((cy+1.)*size*.5)
        sy=slice(max(y-24,0),min(y+25,size))
        sx=slice(max(x-24,0),min(x+25,size))
        yy,xx=np.mgrid[sy,sx]
        dx=(xx+.5)/256.-1.-cx
        dy=(yy+.5)/256.-1.-cy
        u=(dx*cs+dy*sn)/rx
        v=(dy*cs-dx*sn)/ry+.21*u*u
        zz=cz+.012*(1.-abs(v))+.03*u
        mask=(np.abs(u)**1.56+abs(v)<1.) & (zz>depth[sy,sx])
        depth[sy,sx][mask]=zz[mask]
        tone=round(255*rng.uniform(.18,.95))
        tex[sy,sx,0][mask]=np.clip((zz[mask]*.5+.5)*255.,0.,255.)
        vein=np.exp(-np.abs(v[mask])*25.)+.35*np.maximum(0.,np.cos(25.*u[mask]-10.*abs(v[mask])))**10
        tex[sy,sx,1][mask]=np.clip(tone+50*v[mask]+47*vein,0,255)
        tex[sy,sx,2][mask]=round(255*rng.random())
        tex[sy,sx,3][mask]=255
    tex.tofile(out/'foliage.bin')
def meadow():
    volume=np.fromfile(WORK/'volume.bin',dtype=np.uint8).reshape(128,400,608)
    # Highest open lawn per map column. Keep traffic surfaces and roofs clear.
    valid=np.isin(volume[:-2],[6,30]) & (volume[1:-1]==0) & (volume[2:]==0)
    heights=np.max(valid*np.arange(1,127,dtype=np.uint8)[:,None,None],axis=0)
    garden=np.zeros_like(heights)
    garden[128+18:128+143,76:135]=1
    cover=np.stack([heights,garden],axis=-1).astype('u1')
    cover.tofile(out/'meadow.bin')
    print('grass cells',np.count_nonzero(heights))
if __name__=='__main__':
    clusters()
    foliage()
    meadow()
