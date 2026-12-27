"""West campus. The pool is rotated with respect to the block grid."""
from masonry import *
from interiors import slab

def swim():
    # Recover the two pool axes from the shipped water cells using principal components.
    z,x=np.where(V[10,128-8:128+57,:60]==13)
    points=np.column_stack([x+.5,z-7.5])
    center=points.mean(0)
    eig,rot=np.linalg.eigh(np.cov(points.T))
    rot[:,0]*=np.sign(rot[0,0])
    rot[:,1]*=np.sign(rot[1,1])
    length,width=np.sqrt(eig[::-1]*12)
    print('pool axes',center,rot[:,1],length,width)
    class Pool(Plane):
        def q(self,a,b,c,d,m,k=1.):
            def point(a):
                x,h,z=a
                return (center[0]+x*rot[0,0]+z*rot[0,1],h,center[1]+x*rot[1,0]+z*rot[1,1])
            super().q(point(a),point(b),point(c),point(d),m,k)
    f=Pool('z',0)
    # The raised stone starting blocks are being replaced by a full set for both ends.
    for x0,z0 in [(54,51),(41,-8)]:
        for i in range(6):
            x,z=x0-i*4,z0+i
            if V[11,z+128,x]==1:cut(x,x+1,z,z+1,1,2)
    w=width/2
    l=length/2
    slab(f,-w,w,-l,l,1.032,WATERLINE)
    for sign in [-1,1]:
        a,b=sorted((sign*w,sign*(w+1.14)))
        f.box(a,b,.85,1.203,-l-1.06,l+1.06,POOL_TILE)
        u,v=sorted((sign*(w+.52),sign*(w+.85)))
        slab(f,u,v,-l-1,l+1,1.218,LOUVER)
        a,b=sorted((sign*l,sign*(l+1.19)))
        f.box(-w,w,.68,1.229,a,b,POOL_TILE)
        for k in range(8):
            x=-w+(k+.5)*width/8
            f.box(x-.424,x+.424,1.195,1.66,a+.16,b-.16,WHITE_METAL)
            f.box(x-.63,x+.63,1.66,1.746,a+.01,b-.01,BLUE)
            f.box(x-.64,x+.64,1.751,1.816,a,b,IVORY)
            slab(f,x-.616,x+.616,a+.08,b-.08,1.823,BLUE)
    for i in range(1,8):
        x=-w+i*width/8
        for a,b in spans(0,2*pi,8):
            r=.093
            f.q((x+r*cos(a),1.082+r*sin(a),-l),(x+r*cos(b),1.082+r*sin(b),-l),
                (x+r*cos(b),1.082+r*sin(b),l),(x+r*cos(a),1.082+r*sin(a),l),48)
    for x in (-w,w):
        for z in (-17.,6.,19.):
            for dz in (0,1.09):
                for a,b in spans(0,pi,14):
                    s=1 if x>0 else -1
                    f.beam(x+.48*s*cos(a),1.19+.88*sin(a),x+.48*s*cos(b),1.19+.88*sin(b),.08,z+dz,z+dz+.085,WHITE_METAL)
    # Long side fence over the brick perimeter and canopy of the viewing strip.
    for z in (-22.,0.,21.):
        f.box(w+2.88,w+3.18,1.,11.89,z-.139,z+.139,SLATE)
        for t in range(4):
            f.box(w+2.68,w+2.9,11.21,11.836,z-1.29+t*.66,z-.704+t*.66,WHITE_METAL)
    for a,b in spans(-l,l,16):
        f.box(-w-5.42,-w-5.24,1.,5.7,a,a+.168,STEEL)
        f.box(-w-5.24,-w-.82,5.47,5.62,a,a+.11,WHITE_METAL)
        f.box(-w-5.53,-w-.74,5.62,5.694,a,b,GLAZE)
    f.box(-w-.93,-w-.72,5.32,5.64,-l,l,SILL)

def hoop(x,z,sign):
    f=Plane('z',z,sign)
    f.box(x-.664,x+.664,1.,1.62,-.997,.37,BLUE)
    f.box(x-.101,x+.101,1.52,5.22,-.42,-.206,SLATE)
    for r in (4.79,5.62):
        f.box(x-.087,x+.087,r,r+.148,-.382,1.268,STEEL)
    f.box(x-1.38,x+1.38,4.85,6.54,1.254,1.36,GLASSBOARD)
    for w,l,h in [(1.334,4.896,6.5),(.452,5.056,5.717)]:
        for y in [l,h]:f.box(x-w,x+w,y-.033,y+.033,1.365,1.389,IVORY)
        for i in [-w,w]:f.box(x+i-.033,x+i+.033,l,h,1.365,1.389,IVORY)
    f.box(x-.153,x+.153,4.97,5.138,1.384,1.656,RED)
    def hoop_point(a,b,h,r):
        return (x+cos(a)*r,h,1.942+sin(b)*r)
    for a,b in spans(0,2*pi,32):
        f.q(hoop_point(a,a,5.096,.39),hoop_point(b,b,5.096,.39),hoop_point(b,b,5.096,.343),hoop_point(a,a,5.096,.343),RED)
        f.q(hoop_point(a,a,5.032,.39),hoop_point(b,b,5.032,.39),hoop_point(b,b,5.096,.39),hoop_point(a,a,5.096,.39),RED)
        f.q(hoop_point(a,a,5.03,.356),hoop_point(b,b,5.03,.356),hoop_point(b,b,4.447,.224),hoop_point(a,a,4.447,.224),NET)

def gym():
    # Basketball hall, three courts aligned to the six existing standards.
    f=Plane('z',0)
    slab(f,79.79,137.42,211.39,233.61,1.038,COURT)
    for z,sign in [(212.44,1),(232.55,-1)]:
        for x in [87.5,101.5,116.5]:
            c=int(x)
            cut(c-2,c+3,212 if sign==1 else 229,216 if sign==1 else 233,1,8)
            cut(c-1,c+2,211 if sign==1 else 233,212 if sign==1 else 234,1,4)
            hoop(x,z,sign)
    # Original central support columns. Fine acoustic cladding at floor level.
    for z in (216,227):
        f.box(107.91,110.09,1.024,3.126,z-.088,z+2.088,BLUE)
        f.box(107.976,110.024,3.13,16.94,z-.03,z+2.031,PLASTER)
    # Daylight baffles, longitudinal trusses, LED trays and longitudinal clerestories.
    slab(f,80,139,204,238,16.89,SLATE)
    for x in np.arange(81.,139.,3.5):
        f.box(x-.08,x+.08,16.29,16.9,204,238,STEEL)
        f.box(x-.21,x+.21,16.18,16.3,204,238,WHITE_METAL)
        for z in [208,215.,222.,229.,236.]:
            f.box(x-.217,x+.217,15.946,16.186,z-1.51,z+1.51,STEEL)
            f.box(x-.174,x+.174,15.89,15.95,z-1.44,z+1.44,SOFTLIGHT)
    for z in [210.,218.,226.,234.]:
        f.box(80,139,14.61,14.765,z-.09,z+.09,WHITE_METAL)
        for i,(a,b) in enumerate(spans(80,139,36)):
            l,h=(14.67,16.68) if i%2 else (16.68,14.67)
            f.beam(a,l,b,h,.102,z-.055,z+.055,WHITE_METAL)
    for z,s in [(212,1),(233,-1)]:
        r=Plane('z',z,s)
        for a in (95,102,109,116,123,136):
            r.box(a-.083,a+2.083,1,2.389,-2.071,.07,GRANITE)
            r.box(a-.047,a+2.047,2.39,16.92,-2.03,.034,BRICK)
            r.box(a-.128,a+2.128,7.766,8.036,-2.109,.113,SILL)
        r.box(81,138,7.613,7.782,-1.93,.212,WHITE_METAL)
        for a,b in [(81,95),(97,102),(104,109),(111,116),(118,123),(125,136)]:
            r.rail(a,b,8.16,-.31,1.216)
    # North facing entrance. The arch profile is fitted to the existing large opening.
    cut(90,130,200,201,8,17)
    cut(90,130,199,200,17,32)
    p=Plane('z',200,-1)
    p.arch(90,130,9.45,6.37,17,-.99,.126,BRICK,.56,66)
    p.box(90,130,17,19.96,0,1,BRICK)
    for a,b in spans(90,130,14):
        p.window(a+.145,b-.145,20.,31.21,.4,2)
        p.box(a-.18,a+.18,19.91,31.27,.12,1.39,SILL)
        for h in (22.86,25.67,28.455):
            p.box(a,b,h,h+.079,.381,.551,STEEL)
    p.box(89.72,130.28,31.21,32,0,1.37,BRICK)
    for h in [17.13,19.81,31.71]:
        p.box(80,140,h,h+.192,.881,1.518,SILL)
    p.box(89.96,130.04,19.22,19.443,1,2.14,SLATE)
    for x in range(91,131,2):p.box(x-.101,x+.101,19.01,19.25,1.,2.27,SILL)
    # Indoor upper sports deck. Original column grid and stair landings remain.
    slab(f,91,129,206,236,19.043,PARQUET)
    for x in [92,101,110,119,128]:
        f.box(x-.077,x+.077,31.55,31.9,206,236,STEEL)
        for z in (210.,217.,224.,231.):
            f.box(x-.141,x+.141,31.49,31.56,z-2,z+2,SOFTLIGHT)

def track():
    piers=[(z,z+2) for z in [5,17,29,41,53,65,77,89,101,117,129,141]]
    for x,sign in [(147,-1),(174,1)]:
        start=x if sign<0 else x-2
        cut(start,start+2,5,143,0,14)
        f=Plane('x',x,sign)
        f.box(5,143,-.06,.011,-2,.04,PAVING)
        for a,b in piers:
            f.plinth(a,b,0,11.96,-2,0,8.95)
        for (_,a),(b,_) in zip(piers,piers[1:]):
            f.arch(a,b,9.06,2.21,11.96,-2,0,BRICK,.355,22)
        f.box(5,143,11.96,14,-2,0,BRICK)
        f.box(4.8,143.2,13.65,13.91,-2.04,.145,SILL)
        f.box(4.84,143.16,12.214,12.317,-2.04,.059,ARCH)
        f.box(5,143,11.877,11.986,-2,.127,ARCH)
    f=Plane('z',0)
    for z in [6,18,30,42,54,66,78,90,102,118,130,142]:
        f.box(149,172,10.89,11.28,z-.19,z+.19,SLATE)
        for x in [153,161,169]:
            f.box(x-.811,x+.811,10.814,10.897,z-.12,z+.12,SOFTLIGHT)
    for x in [149.34,171.54]:
        slab(f,x-.127,x+.127,5,143,.027,GRANITE)

def recreation():
    swim()
    gym()
    track()
