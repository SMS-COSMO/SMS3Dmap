"""Furnishings aligned with the source map. Heights are relative to the courtyard."""
from masonry import *
from joinery import Furnish
from scipy.ndimage import label,find_objects
from contact import stamp

def ranges(row,start):
    change=np.diff(np.r_[False,row,False].astype(int))
    return [(int(a)+start,int(b)+start) for a,b in zip(np.where(change==1)[0],np.where(change==-1)[0])]

def plate(f,a,b,l,t,d,m,k=1.):
    f.q((a,l,d),(a,t,d),(b,t,d),(b,l,d),m,k)

def slab(f,x1,x2,z1,z2,h,m,k=1.):
    f.q((x1,h,z1),(x2,h,z1),(x2,h,z2),(x1,h,z2),m,k)

def chair(x,z,h,side=1,mat=UPHOLSTERY):
    f=Furnish('z',z,side)
    f.box(x-.388,x+.388,h+.50,h+.61,-.357,.33,mat)
    f.box(x-.365,x+.365,h+.6,h+1.16,.281,.36,mat)
    f.box(x-.068,x+.068,h+.075,h+.505,-.068,.068,STEEL)
    for a in [-.3,.3]:
        f.box(x-.311,x+.311,h+.024,h+.081,a-.043,a+.043,STEEL)
    f.box(x-.04,x+.04,h+.024,h+.076,-.31,.31,STEEL)

def table(x,z,w,d,h,m=OAK):
    f=Furnish('z',z)
    f.box(x-w/2,x+w/2,h+.907,h+1.,-d/2,d/2,m)
    for k in [-1,1]:
        a=x+k*(w/2-.121)
        for sign in (-1,1):
            s=d*.37*sign
            f.box(a-.042,a+.042,h+.003,h+.91,s-.042,s+.042,STEEL)
        f.box(a-.047,a+.047,h+.814,h+.906,-d*.412,d*.412,STEEL)
    f.box(x-w*.44,x+w*.44,h+.62,h+.9,-.06,.06,SLATE)

def shelf(x0,x1,z,h,height,levels,axis='z'):
    f=Plane(axis,z)
    f.box(x0,x1,h,h+height,-.225,.225,WALNUT)
    num=max(1,round((x1-x0)/1.68))
    for i,(a,b) in enumerate(spans(x0,x1,num)):
        f.box(a,a+.092,h,h+height,-.475,.475,OAK)
    f.box(x1-.079,x1,h,h+height,-.475,.475,OAK)
    for j,(a,b) in enumerate(spans(h+.18,h+height,levels)):
        for sign in [-1,1]:
            f.face(x0+.068,x1-.068,a+.04,b-.044,sign*.399,BOOKS,.95+.04*cos(3.8*j))
        f.box(x0,x1,a-.064,a+.035,-.47,.47,OAK)
    f.box(x0,x1,h+height-.1,h+height,-.475,.475,OAK)
    f.box(x0,x1,h,h+.158,-.448,.448,WALNUT)
    f.box(x0,x1,h+height-.14,h+height-.088,-.491,.491,SOFTLIGHT)

def library():
    # Desk islands, transverse passages and entrances from C/D retain their actual positions.
    cut(260,319,87,95,8,14)
    f=Furnish('z',0)
    slab(f,260,319,87,95,8.016,CARPET)
    for a,b in ranges(V[18,128+92,260:319]!=0,260):
        shelf(a+.044,b-.044,92.5,8.02,5.27,8)
    for a,b in ranges(V[18,128+88,260:319]==60,260):
        x=(a+b)*.5
        table(x,88.55,1.86,2.57,8.03)
        for side in (-1,1):
            for j,z in enumerate((88.01,89.27)):
                # Seats facing across each long table.
                s=Furnish('x',x+side*1.287,side)
                s.box(z-.346,z+.346,8.52,8.65,-.345,.34,UPHOLSTERY)
                s.box(z-.321,z+.321,8.78,9.253,.28,.36,OAK)
                for u in (z-.277,z+.277):
                    s.box(u-.028,u+.028,8.036,8.534,-.25,-.194,STEEL)
                    s.box(u-.028,u+.028,8.036,9.045,.23,.286,STEEL)
        for t in (87.74,89.31):
            f.box(x-.029,x+.029,9.03,9.568,t,t+.058,STEEL)
        f.box(x-.092,x+.092,9.56,9.645,87.44,89.58,WALNUT)
        f.box(x-.086,x+.086,9.542,9.56,87.484,89.53,SOFTLIGHT)
        f.box(x+.23,x+.634,9.036,9.083,88.47,88.99,IVORY)
        f.box(x+.23,x+.634,9.083,9.104,88.47,88.99,RED if a%2 else BLUE)
    for a,b in ranges(V[18,128+94,260:319]==60,260):
        x=a+.5
        f.box(x-1.41,x+1.41,8.967,9.072,94.06,94.99,OAK)
        f.box(x-.066,x+.066,8.02,9.,94.14,94.95,SLATE)
        chair(x,93.767,8.03,-1)
    # Ceiling follows the long book wall, with recessed timber ribs and continuous lighting.
    vault=Plane('x',260)
    for l,r in [(87.,92.07),(92.07,95.)]:
        w=r-l
        p=[(l+w*i/24,13.24+.69*sin(pi*i/24)) for i in range(25)]
        vault.profile(p,[(u,y+.11) for u,y in p],0,59,SLATE)
        for j in np.arange(.21,59,2.7):
            vault.profile([(u,y-.126) for u,y in p],p,j,j+.089,WALNUT)
        for z in [l+.18,r-.18]:
            f.box(260,319,13.102,13.245,z-.088,z+.088,SOFTLIGHT)
    for z in (88.54,91.25):
        for a,b in spans(260,319,13):
            f.box(a+.37,b-.37,12.63,12.74,z-.109,z+.109,STEEL)
            f.box(a+.46,b-.46,12.578,12.64,z-.081,z+.081,SOFTLIGHT)
            for x in [a+.68,b-.68]:f.box(x-.024,x+.024,12.68,13.9,z-.024,z+.024,STEEL)
    # Frame the existing glass partition without closing off the entrance cross passages.
    for x in range(262,318,2):
        f.box(x-.049,x+.049,8.02,13.22,86.98,87.149,SLATE)
    for y in [8.17,11.98,13.17]:f.box(261,318,y,y+.082,86.97,87.13,SLATE)

def school_seat(f,x,z,h):
    # Shared side frames support both seat and writing surface, leaving legroom in between.
    f.box(z-.558,z+.558,h+.913,h+1.,x-.53,x+.147,DESK)
    f.box(z-.49,z+.49,h+.655,h+.89,x-.495,x-.435,OAK)
    f.box(z-.49,z+.49,h+.655,h+.701,x-.48,x+.08,WALNUT)
    f.box(z-.402,z+.402,h+.495,h+.575,x+.204,x+.765,OAK)
    f.box(z-.398,z+.398,h+.814,h+1.17,x+.706,x+.776,OAK)
    for sign in (-1,1):
        a=z+sign*.343
        f.box(a-.032,a+.032,h+.014,h+.078,x-.43,x+.085,STEEL)
        f.box(a-.029,a+.029,h+.046,h+.922,x-.205,x-.13,SLATE)
        f.box(a-.029,a+.029,h+.02,h+.932,x+.673,x+.731,SLATE)
        f.box(a-.029,a+.029,h+.02,h+.515,x+.279,x+.337,SLATE)
        f.box(a-.036,a+.036,h+.435,h+.5,x+.248,x+.724,SLATE)

def classroom(x,z,w,d,h):
    f=Furnish('x',0)
    end=z+d
    mid=z+d*.5
    # The original four-unit clear height is fixed between two navigable floor plates.
    slab(f,z,z+d,x,x+w,h+.018,TRACTION)
    slab(f,z,z+d,x,x+w,h+3.967,PLASTER)
    for r in (x+.022,x+w-.022):
        f.face(z,end,h+.05,h+3.945,r,PLASTER)
        f.face(z,end,h+.04,h+.19,r+(.016 if r<x+1 else -.016),SLATE)
    b=min(3.,d*.32)
    f.box(mid-b,mid+b,h+1.023,h+3.216,x+.052,x+.174,STEEL)
    f.face(mid-b+.08,mid+b-.08,h+1.124,h+3.133,x+.185,BOARD)
    f.box(mid-b-.09,mid+b+.09,h+1.,h+1.108,x+.16,x+.315,WHITE_METAL)
    f.box(mid-1.64,mid+1.64,h+1.17,h+3.103,x+.183,x+.232,BLACK)
    f.face(mid-1.565,mid+1.565,h+1.242,h+3.03,x+.248,SCREEN)
    for s in (-1,1):
        # Wall speakers mounted above the two chalk panels.
        u=mid+s*(b+.36)
        f.box(u-.186,u+.186,h+2.77,h+3.37,x+.04,x+.277,STEEL)
        f.face(u-.135,u+.135,h+2.813,h+3.33,x+.284,LOUVER)
    # Drapes use the exterior window row only, leaving the door wall undisturbed.
    for edge,s in ((z,1),(z+d,-1)):
        glass=V[12+h,128+edge-int(s>0),x:x+w]==7
        if glass.mean()<.34:continue
        bay=Plane('z',edge,s)
        bay.box(x+.08,x+w-.08,h+3.675,h+3.813,.04,.254,PALE)
        for a in [x+.096,x+w*.5-.291,x+w-.762]:
            for i in range(12):
                def panel(i,t):
                    return (a+i*(.045+.009*t),h+3.69-t*3.19,.17+.055*cos(i*pi*.5)+.025*t)
                bay.q(panel(i,0),panel(i,1),panel(i+1,1),panel(i+1,0),LINEN,.85+.091*sin(i*pi*.5))
        bay.box(x+.08,x+w-.08,h+.807,h+.918,.015,.18,PALE)
    for i in range(3):
        f.box(mid+1.79+i*.285,mid+1.981+i*.285,h+1.113,h+1.165,x+.206,x+.263,IVORY)
    f.box(mid-.89,mid+.89,h+.032,h+1.082,x+.81,x+1.47,WALNUT)
    f.box(mid-.97,mid+.97,h+1.08,h+1.19,x+.76,x+1.56,DESK)
    f.face(mid-.75,mid+.75,h+.213,h+.939,x+1.48,OAK)
    # Space at both sides of the door wall plus a central aisle through all desks.
    count=max(2,min(5,int((w-3.1)/1.52)))
    for j,(a,u) in enumerate(spans(x+2.32,x+w-1.07,count)):
        for i in [-2,-1,1,2]:
            t=mid+(abs(i)-.48)*(1 if i>0 else -1)*1.34+(.37 if i>0 else -.37)
            school_seat(f,a+.61,t,h+.028)
            if (i+j)%3==0:
                f.box(t-.28,t+.204,h+1.04,h+1.078,a+.16,a+.51,IVORY)
                f.box(t-.28,t+.204,h+1.08,h+1.104,a+.16,a+.51,BLUE if i>0 else RED)
    for a,u in spans(x+.15,x+w-.15,3):
        for p in (mid-d*.30,mid,mid+d*.30):
            f.box(p-.142,p+.142,h+3.73,h+3.91,a+.39,u-.39,WHITE_METAL)
            f.box(p-.117,p+.117,h+3.701,h+3.737,a+.46,u-.46,SOFTLIGHT)
    f.box(mid-2.49,mid+2.49,h+.75,h+2.52,x+w-.164,x+w-.037,OAK)
    f.face(mid-2.41,mid+2.41,h+.83,h+2.43,x+w-.18,CORK)
    for i in range(6):
        a=mid-2.23+i*.761
        f.face(a,a+.583,h+1.09,h+2.12,x+w-.19,IVORY if i%3 else BLUE)

def classrooms():
    # Accept rectangular blue floor plates only when both end walls and the ceiling are present.
    rooms=[]
    n0=len(quads)
    for floor in (15,21,27,33):
        labels,n=label(V[10+floor]==40)
        for i,(zs,xs) in enumerate(find_objects(labels)):
            w,d=xs.stop-xs.start,zs.stop-zs.start
            if not (8<=w<=14 and 8<=d<=13):continue
            if (labels[zs,xs]==i+1).mean()<.985:continue
            x,z=xs.start,zs.start-128
            if not (190<x<402 and 22<z<205):continue
            y=floor+11
            if (V[y+4,zs,xs]!=0).mean()<.86:continue
            if (V[y:y+2,zs,xs]!=0).mean()>.015:continue
            if min((V[y+1,zs,k]!=0).mean() for k in (x-1,x+w))<.96:continue
            begin=len(quads)
            classroom(x,z,w,d,floor+1)
            group=(floor-15)//6
            stamp(begin,floor+1,x,z,w,d,round((x-190)*4.6)+1024*(group%2),round((z-22)*4.6)+860*(group//2),4.6)
            rooms.append((x,z,w,d,floor+1))
    near_only.append((n0,len(quads)))
    np.savetxt(WORK/'classrooms.txt',np.array(rooms),fmt='%d')
    print('teaching rooms',len(rooms),'quads',len(quads)-n0)


def dining():
    f=Furnish('z',0)
    slab(f,420,458,76,99,.027,TRACTION)
    # Existing raised counter zones in the ground-level dining hall.
    for a,b,c,d in [(421,426,76,80),(433,454,76,80),(421,426,82,89),(433,452,82,89),
                    (421,442,91,94),(430,445,94,98)]:
        for z in range(c,d):
            for p,q in ranges(V[10,z+128,a:b]==1,a):
                cut(p,q,z,z+1,0,1)
        for x in np.arange(a+1.92,b-1.26,4.22):
            for z in np.arange(c+1.51,d-1.,3.44):
                if V[10,int(z)+128,int(x)]!=1:continue
                table(x,z,3.02,1.14,.032)
                for s in (-1,1):
                    f.box(x-1.4,x+1.4,.544,.647,z+.99*s-.263,z+.99*s+.263,OAK)
                    for t in (-1,1):
                        f.box(x+t-.072,x+t+.072,.04,.559,z+.99*s-.169,z+.99*s+.169,STEEL)
                f.box(x-.24,x+.24,1.032,1.242,z-.114,z+.114,IVORY)
    slab(f,420,458,76,99,5.91,PLASTER)
    for a,b in spans(420,457,12):
        f.box(a,a+.158,5.65,5.94,76,99,OAK)
        for z in [78.,83.,88.,93.,97.]:
            f.box(a+.52,b-.46,5.44,5.61,z-.153,z+.153,SLATE)
            f.box(a+.57,b-.51,5.387,5.45,z-.118,z+.118,SOFTLIGHT)
    for z in (76,99):
        for x in np.arange(421,453,2.):
            f.box(x,x+.084,0,5.8,z-.093,z+.093,STEEL)
    for x in [432,442,452]:
        for z in [81,91]:
            if V[12,128+z,x]!=3:continue
            f.box(x-.032,x+2.032,0,1.54,z-.05,z+2.05,WALNUT)
            f.box(x-.057,x+2.057,1.54,1.68,z-.07,z+2.07,BRONZE)

def bunk(x,z,h,side):
    f=Furnish('x',x,side)
    for y in [h+.43,h+2.25]:
        f.box(z,z+3.01,y,y+.164,.022,1.448,OAK)
        f.box(z+.035,z+2.965,y+.166,y+.317,.056,1.402,LINEN)
        f.box(z+.633,z+2.98,y+.317,y+.401,.069,1.414,UPHOLSTERY)
        f.box(z+.075,z+.594,y+.317,y+.51,.222,1.25,IVORY)
        f.box(z+2.38,z+2.87,y+.398,y+.533,.097,1.393,LINEN)
    for u in (z,z+2.9):
        for v in (.028,1.33):f.box(u,u+.11,h,h+3.213,v,v+.111,OAK)
        for y in (.832,1.081,2.764,3.023):
            f.box(u+.019,u+.093,h+y,h+y+.137,.127,1.351,OAK)
    for i in [0,1]:
        f.box(z+.93,z+2.94,h+2.814+i*.208,h+2.908+i*.208,1.34,1.44,OAK)
    for u in [z+.17,z+.857]:
        f.box(u,u+.064,h+.02,h+2.61,1.443,1.52,WALNUT)
    for j in range(5):
        f.box(z+.174,z+.92,h+.237+j*.453,h+.318+j*.453,1.481,1.564,OAK)

def dormitories():
    start=len(quads)
    count=0
    # Straight sections only. Door centres occur at +2.5 and +10.5 within a paired 13-unit bay.
    for x,z,base,modules in [(442,-2,14,4),(503,96,15,3)]:
        f=Furnish('z',0)
        for j in range(modules):
            a=x+j*13
            for h in range(base,base+72,6):
                begin=len(quads)
                if (V[h+9,z+128:z+133,a:a+13]==10).mean()<.87:continue
                for sign in [-1,1]:
                    p=a+6.5+3.25*sign
                    door=p+sign*.75
                    if V[11+h,z+127,int(door)]!=0:continue
                    # No cuts in the corridor or floor. Furniture flanks each source doorway.
                    slab(f,p-3.25,p+3.25,z,z+5,h+.023,TRACTION)
                    slab(f,p-3.25,p+3.25,z,z+5,h+4.971,IVORY)
                    for s in [-1,1]:
                        bunk(p+3.13*s,z+.44,h+.04,-s)
                        f.box(p+3.2*s-.041,p+3.2*s+.041,h,h+4.98,z,z+5,PLASTER)
                    f.box(p-1.63,p+1.63,h+.97,h+1.063,z+3.99,z+4.856,OAK)
                    f.box(p-.1,p+.1,h,h+1.,z+4.03,z+4.84,WALNUT)
                    for s in [-1,1]:
                        f.box(p+.814*s-.332,p+.814*s+.332,h+.54,h+.631,z+3.29,z+3.91,OAK)
                        f.box(p+.814*s-.21,p+.814*s+.21,h,h+.54,z+3.53,z+3.652,SLATE)
                    f.box(p-.162,p+.162,h+4.705,h+4.95,z+.91,z+3.96,SOFTLIGHT)
                    for u in (door-.54,door+.54):
                        f.box(u-.06,u+.06,h,h+2.98,z,z+.136,OAK)
                    f.box(door-.6,door+.6,h+2.91,h+3.055,z,z+.136,OAK)
                    count+=1
                if h==base:stamp(begin,h,a,z,13,5,1490+117*j,1742+int(z>0)*72,9)
    near_only.append((start,len(quads)))
    print('furnished bunk rooms',count)

def rooms():
    start=len(quads)
    library()
    stamp(start,8,260,87,59,8,0,1742,16)
    classrooms()
    start=len(quads)
    dining()
    stamp(start,0,420,76,38,23,0,1880,7)
    dormitories()
    import contact
    contact.save()
