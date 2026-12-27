"""Continuous dormitory envelopes, pitched roofs and long stair stringers on map axes."""
from masonry import *

class Oblique(Plane):
    def __init__(self,p,q,outward):
        super().__init__('z',0)
        self.x,self.z=p
        self.w=hypot(q[0]-self.x,q[1]-self.z)
        self.dx,self.dz=(q[0]-self.x)/self.w,(q[1]-self.z)/self.w
        self.out=outward
        self.p=self.z
    def q(self,a,b,c,d,m,k=1.):
        def world(p):
            u,y,v=p
            return (self.x+u*self.dx-self.out*v*self.dz,y,self.z+u*self.dz+self.out*v*self.dx)
        self.p=0
        super().q(world(a),world(b),world(c),world(d),m,k)
        self.p=self.z
    def reveal(self,start,end):
        # Clear just the narrow strip occupied by a stepped wall. Leave stair cores as-is.
        for u in np.arange(.03,self.w,.24):
            for v in np.arange(-1.89,.36,.25):
                x=int(self.x+u*self.dx-self.out*v*self.dz)
                z=int(np.floor(self.z+u*self.dz+self.out*v*self.dx))
                for h in range(start,end,6):
                    cut(x,x+1,z,z+1,h+2,h+6)

def north():
    # Tangents fitted from the outer brick and glass rows. Every storey follows the original floor.
    banks=[((270.3,-88.05),(341.,-66.26),1,12,14,11),
           ((275.,-112.4),(303.,-101.4),-1,12,14,5),
           ((307.,-100.33),(348.,-93.06),-1,12,14,7),
           ((351.3,-49.65),(396.45,-4.35),1,12,12,10),
           ((355.9,-63.1),(412.9,-49.96),-1,12,12,9),
           ((402.6,-4.22),(413.17,-49.98),1,12,12,7)]
    windows=0
    for p,q,s,base,count,n in banks:
        f=Oblique(p,q,s)
        top=base+count*6
        f.reveal(base,top)
        # Thin exterior planes, true window recesses and precast ledges.
        for floor in range(count):
            h=base+floor*6
            f.box(0,f.w,h-.03,h+2.42,-1.26,.124,BRICK)
            f.box(0,f.w,h+5.66,h+6.032,-1.26,.124,BRICK)
            f.box(0,f.w,h+2.286,h+2.43,-.36,.234,SILL,1.,False)
            for j,(a,b) in enumerate(spans(0,f.w,n)):
                x=(a+b)*.5
                l,r=a+.73,b-.73
                for lo,hi in [(a,l),(r,b)]:
                    f.box(lo,hi,h+2.396,h+5.72,-1.12,.126,BRICK,1.,False)
                f.light_group(a,b)
                f.face(l,r,h+2.356,h+5.751,-.209,GLASS)
                for u in (l+.051,x,r-.051):
                    f.face(u-.065,u+.065,h+2.39,h+5.71,-.106,STEEL)
                f.face(l,r,h+4.87,h+4.962,-.092,STEEL)
                f.box(l-.12,r+.12,h+2.255,h+2.472,-.364,.46,SILL,1.,False)
                f.box(l-.09,r+.09,h+5.47,h+5.726,-.27,.312,ARCH,.95,False)
                if (j+n)%3==0:
                    for i in range(5):
                        y=h+2.63+i*.173
                        f.face(l+.04,r-.04,y,y+.05,.352,STEEL)
                windows+=1
        for a,b in spans(0,f.w,n):
            f.box(a,a+.255,base,top+.59,.105,.375,ARCH)
        f.box(f.w-.26,f.w,base,top+.59,.105,.375,ARCH)
        f.box(0,f.w,top,top+1.91,-1.37,.19,BRICK)
        for y,e,m in [(top-.11,.61,SILL),(top+.36,.4,SLATE),(top+1.86,.48,SILL)]:
            f.box(-.12,f.w+.12,y,y+.193,-1.52,e,m)
    print('oblique dormitory window groups',windows)

def roofs():
    # Each wing has two offset pitched roof runs. The gap between them is an existing service lane.
    roofs=0
    for z,h,x0,x1 in [(72,39,192,260),(72,39,319,402),(123,33,192,260),(123,33,319,402),
                       (180,33,192,260),(180,33,319,366)]:
        for a in (z-1,z+13):
            surface=V[10+h:13+h,128+a:128+a+12,x0:x1]==14
            alive=surface.any(0).sum(0)>=6
            # Do not cap open stairs and atria where there is no tiled slope.
            from interiors import ranges
            for l,r in ranges(alive,x0):
                if r-l<3:continue
                removed=erased[10+h:13+h,128+a:128+a+12,l:r]
                removed|=surface[:,:,l-x0:r-x0]
                f=Plane('x',0)
                p=[(a-.18,h+.21),(a+.11,h+.28),(a+5.98,h+3.033),(a+11.91,h+.28),(a+12.18,h+.21)]
                f.profile(p,[(u,y+.16) for u,y in p],l-.053,r+.053,ROOF)
                f.box(a+5.885,a+6.13,h+3.05,h+3.248,l-.069,r+.069,SLATE)
                for v in (a-.19,a+12.):
                    f.box(v,v+.192,h+.066,h+.285,l-.068,r+.068,STEEL)
                    f.box(v-.026,v+.223,h+.216,h+.305,l-.075,r+.075,SILL)
                for u in [l-.089,r-.037]:
                    f.profile(p,[(v,y+.26) for v,y in p],u,u+.124,SILL)
                roofs+=1
    print('pitched roof runs',roofs)

def west_wing():
    # The exposed gallery steps one grid cell in Z every four X units.
    for start,end,modules in [((190.7,18.39),(244.,31.91),5),((196.12,-3.51),(190.7,18.39),2)]:
        f=Oblique(start,end,1)
        for u in np.arange(0,f.w,.24):
            for v in np.arange(-1.6,1.5,.24):
                x=int(f.x+u*f.dx-v*f.dz)
                z=int(np.floor(f.z+u*f.dz+v*f.dx))
                cut(x,x+1,z,z+1,14,41)
        for a,b in spans(0,f.w,modules):
            for side in [a,b-.558]:
                f.box(side,side+.558,14.,39.65,-1.12,.162,BRICK)
                f.box(side+.104,side+.444,14.21,38.19,.162,.295,ARCH)
            for h in range(14,38,6):
                f.box(a,b,h,h+2.29,-1.41,0,BRICK)
                f.box(a+.52,b-.52,h+2.29,h+2.879,-.7,.01,ARCH)
                f.box(a+.52,b-.52,h+2.873,h+3.02,-.76,.15,SILL)
                f.box(a+.5,b-.5,h+5.72,h+6.,-1.31,.11,BRICK)
                f.box(a+.55,b-.55,h+3.55,h+3.642,-.39,-.28,STEEL)
                for left,right in spans(a+.67,b-.64,12):
                    f.face(left,left+.046,h+3.,h+3.582,-.317,STEEL)
        f.box(0,f.w,37.88,40.7,-1.84,.42,BRICK)
        for y,d in [(38.08,.66),(40.28,.62),(40.72,.795)]:
            f.box(-.06,f.w+.076,y,y+.17,-1.634,d,SILL)

def silhouettes():
    # Inset distant shells for the four separate tall dormitory footprints. A single
    # chunk cut-off can otherwise remove the top/far end while leaving its facade.
    from scipy.spatial import ConvexHull
    from scipy.ndimage import binary_closing,label,find_objects
    from shapely.geometry import Polygon
    solid=np.any(V[75:82]!=0,axis=0)
    ids,n=label(binary_closing(solid,iterations=2))
    count=0
    f=Plane('z',0)
    for i,(zs,xs) in enumerate(find_objects(ids),1):
        j,k=np.where(ids[zs,xs]==i)
        if len(j)<100:continue
        target=V[75:,zs,xs]
        area=np.sum(target!=0,axis=(1,2))
        top=65+int(np.flatnonzero(area>len(j)*.245).max())
        pts=np.column_stack((xs.start+k+.5,zs.start+j-127.5))
        plan=Polygon(pts[ConvexHull(pts).vertices]).simplify(.75).buffer(-.56,join_style=2)
        c=plan.centroid
        perimeter=list(plan.exterior.coords)
        for (x,z),(u,w) in zip(perimeter,perimeter[1:]):
            f.q((x,1.9,z),(x,top,z),(u,top,w),(u,1.9,w),49)
            f.q((x,top,z),(u,top,w),(c.x,top,c.y),(c.x,top,c.y),50)
        count+=1
    assert count==4
    print('distant buildings',count)

def services():
    from scipy.ndimage import label,find_objects
    vents=0
    # Identify isolated short housings in the valley between roof runs.
    for z,h in [(72,39),(123,33),(180,33)]:
        for l,r in [(193,260),(319,401 if z!=180 else 366)]:
            mask=V[h+11,z+138:z+143,l:r]==1
            groups,n=label(mask)
            for zs,xs in find_objects(groups):
                a,b=l+xs.start,l+xs.stop
                c,d=z+10+zs.start,z+10+zs.stop
                if max(b-a,d-c)>3 or not np.all(mask[zs,xs]):continue
                cut(a,b,c,d,h,h+2)
                w=Plane('z',0)
                w.box(a+.04,b-.04,h-.1,h+.27,c+.04,d-.04,SLATE)
                w.box(a+.083,b-.083,h+.25,h+1.43,c+.083,d-.083,WHITE_METAL,.83)
                w.box(a+.018,b-.018,h+1.426,h+1.532,c+.016,d-.016,SILL)
                for edge in (c+.069,d-.069):
                    w.face(a+.162,b-.162,h+.4,h+1.302,edge,LOUVER)
                x,t=(a+b)*.5,(c+d)*.5
                rad=min(b-a,d-c)*.327
                for u,v in spans(0,2*pi,16):
                    def fan(k,r,y):return x+r*cos(k),h+y,t+r*sin(k)
                    w.q(fan(u,rad,1.543),fan(v,rad,1.543),fan(v,.011,1.545),fan(u,.011,1.545),STEEL)
                    w.q(fan(u,rad*.88,1.553),fan(v,rad*.88,1.553),fan(v,rad*.82,1.553),fan(u,rad*.82,1.553),SLATE)
                vents+=1
    print('roof equipment',vents)
    # Sloped soffits follow the underside of the original steps. Treads remain navigable.
    for x,s in [(268,1),(311,-1)]:
        wall=Plane('x',x,s)
        for i in (4,8,12):
            q=[(101,i+.673),(103.21,i+.673),(107.08,i-1.21),(112.92,i-1.21),(116.79,i+.673),(119,i+.673)]
            wall.profile(q,[(u,y+.358) for u,y in q],-3.,-.902,PLASTER,.92)
            wall.profile(q,[(u,y+.81) for u,y in q],-1.103,-.878,SLATE)

def extensions():
    north()
    roofs()
    west_wing()
    silhouettes()
    services()
