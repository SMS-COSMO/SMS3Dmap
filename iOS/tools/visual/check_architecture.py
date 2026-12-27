"""Validate shipped model data and check that navigation corridors stay visually open."""
import numpy as np
from pathlib import Path
import zipfile,struct,zlib,sys
from export import ROOT,WORK
from functools import lru_cache

def inspect(ipa):
    if ipa:
        pkg=zipfile.ZipFile(ROOT/'build/SMS3Dmap-B10-unsigned.ipa')
        before=zipfile.ZipFile(ROOT.parent/'CampusLab/build/SMS3Dmap-B9-unsigned.ipa')
        names=[p for p in pkg.namelist() if p.endswith('.cck')]
        assert len(names)==732 and all(pkg.read(n)==before.read(n) for n in names)
        print('Original region data identical:',len(names))
        blob=pkg.read('Payload/SMS3Dmap.app/MapData/textures/campus/facades.bin')
    else:
        blob=(ROOT/'Resources/textures/campus/facades.bin').read_bytes()
    size,n=struct.unpack_from('<II',blob)
    raw=zlib.decompress(blob[8+28*n:])
    assert size==len(raw)
    v=np.frombuffer(raw,dtype=[('pos','<u2',3),('material','u1'),('tone','u1'),('normal','i1',4),('uv','<f2',2)])
    p=v['pos']/[96,128,128]+[0,-64,-128]
    start=0
    for i in range(n):
        c,*box=struct.unpack_from('<I6f',blob,8+28*i)
        c&=0x3fffffff
        q=p[start:start+c]
        assert np.allclose(q.min(0),box[:3],atol=.004) and np.allclose(q.max(0),box[3:],atol=.004)
        start+=c
    assert start==len(v) and np.isfinite(v['uv']).all()
    assert v['material'].max()<=50 and np.min(np.linalg.norm(v['normal'][:,:3].astype(float),axis=1))>125
    print('Model vertex bytes',size,'sectors',n,'triangles',len(v)//3)
    tri=p.reshape(-1,3,3)[v['material'][::3]<49]
    # Check every rounded part with its conservative outer box, including the furniture legs.
    pack=pkg.read('Payload/SMS3Dmap.app/MapData/textures/campus/joinery.bin') if ipa else (ROOT/'Resources/textures/campus/joinery.bin').read_bytes()
    size,groups=struct.unpack_from('<II',pack)
    offset=8+groups*28+132*6
    assert size==len(pack)-offset
    records=np.frombuffer(pack[offset:],'<u2').reshape(-1,8)
    lo=records[:,:3]/[96,128,128]+[0,-64,-128]
    hi=records[:,4:7]/[96,128,128]+[0,-64,-128]
    assert (hi>lo).all()
    start=0
    for j in range(groups):
        n,*bounds=struct.unpack_from('<I6f',pack,8+j*28)
        assert np.allclose(lo[start:start+n].min(0),bounds[:3],atol=.006)
        assert np.allclose(hi[start:start+n].max(0),bounds[3:],atol=.006)
        start+=n
    assert start==len(records)
    print(start,'rounded parts in',groups,'batches')
    corners=np.array([[0,0,0],[1,0,0],[1,0,1],[0,0,1],[0,1,0],[1,1,0],[1,1,1],[0,1,1]])
    boxes=np.where(corners[None,:,:],hi[:,None,:],lo[:,None,:])
    faces=[0,1,5,5,4,0,1,2,6,6,5,1,2,3,7,7,6,2,3,0,4,4,7,3]
    tri=np.concatenate([tri,boxes[:,faces].reshape(-1,3,3)])
    V=np.fromfile(WORK/'volume.bin',np.uint8).reshape(128,400,608)
    low=tri[:,:,1].min(1)
    high=tri[:,:,1].max(1)
    @lru_cache(None)
    def slice_at(h):
        y=h-53.
        cross=tri[(low<=y)&(high>y)]
        a=cross
        b=np.roll(cross,1,axis=1)
        keep=(a[:,:,1]>y)!=(b[:,:,1]>y)
        a,b=a[keep],b[keep]
        pts=a+(b-a)*((y-a[:,1])/(b[:,1]-a[:,1]))[:,None]
        return pts[:,[0,2]].reshape(-1,2,2)
    def test(z0,z1,x0,x1,heights=(.55,1.54)):
        for h in heights:
            lines=slice_at(h)
            lo,hi=lines.min(1),lines.max(1)
            hit=(lo[:,0]<x1)&(hi[:,0]>x0)&(lo[:,1]<z1)&(hi[:,1]>z0)
            assert not hit.any(),(h,x0,z0,lines[hit][:3])
    for height in [.55,1.57]:
        lines=slice_at(height)
        pts=np.linspace(lines[:,0],lines[:,1],50).reshape(-1,2)
        x,z=np.floor(pts).astype(int).T
        ok=(V[10,z+128,x]==0)&(V[11,z+128,x]==0)
        x,z=x[ok],z[ok]
        dist=np.max(abs(pts[ok]%1-.5),axis=1)
        bad=sorted({(int(i),int(j)) for i,j in zip(x[dist<.27],z[dist<.27])})
        assert not bad,(height,bad)
        print('No new mesh through sampled vacant cell centres at',height)
    test(82,267,289.24,289.76)
    test(168,207,278.3,300.7)
    test(94,98,280.35,298.65)
    for a,b in [(256.6,259.45),(319.55,322.4)]:
        test(126,174,a,b)
    for a,b in [(125,132),(134,137),(139,146),(148,153),(155,162),(164,171)]:
        for x in (260,317):test(a+.35,b-.35,x-.2,x+2.2)
    for x in (267,311):test(107.35,112.65,x-.14,x+1.14)
    test(177.32,178.68,254.75,256.16)
    print('Clear at two heights: centre line, portal, library, both cloisters, 12 archways, 2 stair entrances and west doorway')
    rooms=np.loadtxt(WORK/'classrooms.txt',dtype=int,ndmin=2)
    assert len(rooms)==64 and (v['material']==46).sum()==len(rooms)*6
    test(90.25,91.71,260.5,318.5,(8.55,9.55))
    test(89.28,90.72,422,448)
    for x,z,w,d,h in rooms:
        test(z+d*.5-.37,z+d*.5+.37,x+1.67,x+w-.55,(h+.56,h+1.56))
    print('Library reading aisle, dining aisle and',len(rooms),'classroom aisles clear')
    count=0
    for x,z,base,modules in [(442,-2,14,4),(503,96,15,3)]:
        for h in range(base,base+72,6):
            for j in range(modules):
                for offset in (2.5,10.5):
                    door=x+13*j+offset
                    test(z-.09,z+3.16,door-.29,door+.29,(h+.55,h+1.55))
                    count+=1
    print(count,'dormitory entrances and approaches clear')
if __name__=='__main__':inspect('--ipa' in sys.argv)
