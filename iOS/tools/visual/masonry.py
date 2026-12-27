"""Offline facade modeller. Distances are measured in map units, heights above the south plaza."""
from math import cos, sin, pi, hypot, ceil, sqrt
import struct
import zlib
import numpy as np
from export import WORK,ROOT

OUT=ROOT/'Resources/textures/campus'
(BRICK,STONE,SILL,STEEL,GLASS,ROOF,GRANITE,PAVING,LAMP,BRONZE,LOUVER,GLAZE,ARCH,WOOD,PALE,SLATE)=range(16)
LETTER=18
(OAK,WALNUT,UPHOLSTERY,PLASTER,BOARD,DESK,PARQUET,COURT,POOL_TILE,BOOKS,
 WHITE_METAL,SOFTLIGHT,GLASSBOARD,RED,BLUE,BLACK,LINEN,IVORY,CORK,SLATS,CARPET,
 COURT_LINES,WATERLINE,NET,POOL_WALL,TRACK,TRACTION,SCREEN,BOARD_TEXT)=range(19,48)
near_only=[]
V=np.fromfile(WORK/'volume.bin',np.uint8).reshape(128,400,608)
erased=np.zeros((128,400,608),bool)
quads=[]
attributes=[]

def cut(x0,x1,z0,z1,h0,h1):
    assert 0<=x0<x1<=608 and -128<=z0<z1<=272 and 0<=h0+10<h1+10<=128
    erased[h0+10:h1+10,z0+128:z1+128,x0:x1]=True

def spans(a,b,n):
    return [(a+i*(b-a)/n,a+(i+1)*(b-a)/n) for i in range(n)]

class Plane:
    """Local coordinates are distance along a facade, height and outward projection."""
    def __init__(self,axis,origin,sign=1):
        self.xface=axis=='x'
        self.p=origin
        self.s=sign
        self.room=0

    def light_group(self,a,b):
        self.room=1+(int((a+b)*7)+int(self.p)*19)%126

    def q(self,a,b,c,d,m,k=1.):
        if self.xface:
            quads.append([(self.p+self.s*z,y-53,x) for x,y,z in (a,b,c,d)])
        else:
            quads.append([(x,y-53,self.p+self.s*z) for x,y,z in (a,b,c,d)])
        attributes.append((m,k,self.room if m==GLASS else 0))

    def face(self,a,b,l,t,d,m,k=1.):
        self.q((a,l,d),(b,l,d),(b,t,d),(a,t,d),m,k)

    def box(self,a,b,l,t,r,d,m,k=1.,back=True):
        if not (b>a and t>l and d>r):raise ValueError((a,b,l,t,r,d))
        self.face(a,b,l,t,d,m,k)
        if back:self.face(a,b,l,t,r,m,k*.92)
        for y,j in [(t,1.),(l,.78)]:
            self.q((a,y,r),(a,y,d),(b,y,d),(b,y,r),m,k*j)
        for x in (a,b):
            self.q((x,l,r),(x,t,r),(x,t,d),(x,l,d),m,k*.9)

    def beam(self,x0,y0,x1,y1,w,r,d,m,k=1.,solid=True):
        s=w*.5/hypot(x1-x0,y1-y0)
        u=(y1-y0)*s
        v=(x0-x1)*s
        a,b,c,e=(x0+u,y0+v),(x1+u,y1+v),(x1-u,y1-v),(x0-u,y0-v)
        self.q((*a,d),(*b,d),(*c,d),(*e,d),m,k)
        if solid:
            self.q((*a,r),(*b,r),(*c,r),(*e,r),m,k)
            for i,j in [(a,b),(c,e)]:
                self.q((*i,r),(*j,r),(*j,d),(*i,d),m,k*.79)

    def profile(self,p,q,r,d,m,k=1.,front=True,back=True):
        # Connect parallel polylines, including the reveals at both edges.
        for a,b,e,f in zip(p,p[1:],q,q[1:]):
            if front:self.q((*a,d),(*b,d),(*f,d),(*e,d),m,k)
            if back:self.q((*a,r),(*b,r),(*f,r),(*e,r),m,k*.94)
            self.q((*a,r),(*b,r),(*b,d),(*a,d),m,k*.8)
            self.q((*e,r),(*f,r),(*f,d),(*e,d),m,k)

    def arch(self,a,b,s,rise,top,r,d,m=BRICK,ring=.32,n=20):
        """Elliptical spring, full vaulted soffit, keystones and a recessed mortar joint."""
        x=(a+b)/2
        w=(b-a)/2
        def curve(extra):
            return [(x-(w+extra)*cos(i*pi/n),s+(rise+extra)*sin(i*pi/n)) for i in range(n+1)]
        base=curve(0)
        self.profile(base,[(u,top) for u,y in base],r,d,m)
        if ring:
            inner=curve(-.014)
            outer=curve(ring)
            self.profile(inner,outer,d+.003,d+.072,ARCH if m==BRICK else SILL,.91,back=False)
            for i in range(1,n):
                self.beam(*inner[i],*outer[i],.023,0,d+.074,STONE,.65,False)
        return base

    def fanlight(self,a,b,s,rise,l,d,spokes=6):
        self.light_group(a,b)
        x=(a+b)*.5
        w=(b-a)*.5
        curve=[(x-w*cos(i*pi/20),s+rise*sin(i*pi/20)) for i in range(21)]
        for p,q in zip(curve,curve[1:]):
            self.q((*p,d),(*q,d),(q[0],s,d),(p[0],s,d),GLASS,.82)
        inner=[(x+(u-x)*.37,s+(y-s)*.40) for u,y in curve]
        for p,q in zip(inner,inner[1:]):
            self.beam(*p,*q,.067,0,d+.06,STEEL,solid=False)
        for i in range(1,spokes):
            theta=pi*i/spokes
            self.beam(x+.37*w*cos(theta),s+.4*rise*sin(theta),x+w*cos(theta),s+rise*sin(theta),.065,d,d+.08,STEEL)
        self.window(a,b,l,s,d,max(3,spokes-1),high=False)

    def window(self,a,b,l,t,d,n=3,door=False,high=True,mat=GLASS):
        # Shallow aluminium extrusions sit in front of the glass plane.
        self.light_group(a,b)
        self.face(a,b,l,t,d,mat)
        for x in (a+.065,b-.065):
            self.box(x-.065,x+.065,l,t,d-.09,d+.15,STEEL,back=False)
        for i in range(1,n):
            x=a+(b-a)*i/n
            self.box(x-.038,x+.038,l,t,d-.02,d+.117,STEEL,1.2,False)
        for y in [l+.057,t-.057]+([t-min(1.,(t-l)*.27)] if high else []):
            self.box(a,b,y-.055,y+.055,d-.03,d+.13,STEEL,1.15,False)
        if door:
            self.box(a,b,l+.15,l+.27,d,d+.14,SLATE)
            self.face(a,b,l+1.48,l+1.57,d+.135,PALE)
            for x in ((a+b)/2-.18,(a+b)/2+.18):
                self.box(x-.041,x+.041,l+.82,l+1.92,d+.194,d+.26,BRONZE)
                for h in (.9,1.83):self.box(x-.035,x+.035,l+h-.035,l+h+.035,d,d+.21,STEEL)

    def rail(self,a,b,l,d,height=1.33):
        for h in (.13,height-.18,height):
            self.box(a,b,l+h-.038,l+h+.038,d-.055,d+.055,STEEL if h!=height else BRONZE)
        for x,_ in spans(a,b,ceil((b-a)/.27)):
            self.beam(x,l+.08,x,l+height,.037,d-.022,d+.022,STEEL)
        for x,_ in spans(a,b,ceil((b-a)/1.65)):
            self.box(x-.05,x+.05,l,l+height,d-.043,d+.043,STEEL)

    def plinth(self,a,b,l,t,r,d,band=3.52,m=BRICK):
        self.box(a,b,l,t,r,d,m)
        for h,w,ext,mat in [(l,.59,.097,GRANITE),(l+.59,.115,.14,SILL),
                             (l+band-.22,.095,.033,STONE),(l+band,.16,.083,SILL)]:
            self.box(a-ext,b+ext,h,h+w,r-ext,d+ext,mat)

def write():
    # Four uint32 channels = one replacement bit for each of 128 independent levels.
    mask=np.packbits(erased.transpose(1,2,0),axis=-1,bitorder='little')
    points=np.array(quads,np.float32)
    attr=np.asarray(attributes,np.float32)
    from joinery import write_instances
    keep=write_instances(points)
    flags=np.zeros(len(points),np.uint8)
    for a,b in near_only:flags[a:b]=1
    points,attr,flags=points[keep],attr[keep],flags[keep]
    # Choose the shorter diagonal at collapsed triangle ends.
    tri=points[:,[0,1,2,2,3,0]].reshape(-1,3,3)
    normal=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    length=np.linalg.norm(normal,axis=1)
    ok=length>1e-6
    normal=normal[ok]/length[ok,None]
    tri=tri[ok]
    mat,k,room=attr.repeat(2,axis=0)[ok].T
    # Short-range mesh sectors are culled on the CPU, without needing per-frame allocations.
    near=flags.repeat(2)[ok]
    near[mat>=49]=2
    mid=tri.mean(axis=1)
    cell=np.floor(mid/[32,32,32]).astype(int)
    cell[near==1]=np.floor((mid[near==1]+[0,53,0])/[18,6,18]).astype(int)
    cell=np.column_stack([near,cell])
    cells,ix,counts=np.unique(cell,axis=0,return_inverse=True,return_counts=True)
    order=ix.ravel().argsort(kind='stable')
    dtype=[('pos','<u2',3),('mat','u1'),('tone','u1'),('normal','i1',4),('uv','<f2',2)]
    data=np.zeros((len(tri),3),dtype=dtype)
    pos=np.round((tri-[0,-64,-128])*[96,128,128])
    assert pos.min()>=0 and pos.max()<65536
    data['pos']=pos
    data['normal'][:,:,:3]=np.round(normal*127)[:,None]
    data['normal'][:,:,3]=room[:,None]
    data['mat']=mat[:,None]
    data['tone']=np.clip(np.round(k*160),0,255)[:,None]
    ax=np.abs(normal).argmax(axis=1)
    data['uv'][:,:,0]=np.where((ax==0)[:,None],tri[:,:,2]-144,tri[:,:,0]-288)
    data['uv'][:,:,1]=np.where((ax==1)[:,None],tri[:,:,2]-144,tri[:,:,1]+53)
    # Screens face +X. Camera right is -Z and the emblem's pixel origin is top left.
    panel=tri[mat==SCREEN][:,:,[2,1]]
    if len(panel):
        data['uv'][mat==SCREEN]=(panel.max(1,keepdims=True)-panel)/np.ptp(panel,axis=1,keepdims=True)
    table=[]
    offset=0
    for i,n in enumerate(counts):
        ids=order[offset:offset+n]
        offset+=n
        p=data['pos'][ids].reshape(-1,3)/[96,128,128]+[0,-64,-128]
        category=[0,1<<31,1<<30][int(cells[i,0])]
        table.append(struct.pack('<I6f',3*int(n)|category,*p.min(axis=0),*p.max(axis=0)))
    raw=data[order].tobytes()
    packed=struct.pack('<II',len(raw),len(cells))+b''.join(table)+zlib.compress(raw,7)
    (OUT/'facades.bin').write_bytes(packed)
    (OUT/'facades.rg').write_bytes(mask.tobytes())
    casts=~np.isin(mat,[GLASS,GLAZE,LAMP,SOFTLIGHT,NET,GLASSBOARD]) & (near==0)
    print('near detail',np.count_nonzero(near==1),'of',len(tri),'triangles')
    assert len(cells)<=2048 and len(raw)<=32000000
    tri[casts].tofile(WORK/'archTriangles.bin')
    print('sectors',len(cells),'triangles',len(tri),'vertex bytes',len(raw),'packed bytes',len(packed),'columns',erased.any(axis=0).sum())
