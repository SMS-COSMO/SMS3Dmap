"""Peripheral masonry, dormitory screens and exterior classroom windows."""
from masonry import *
from interiors import ranges

def residence():
    # Upper residential bays repeat at six units, with a brick ventilating screen
    # between the recessed openings of each paired sleeping module.
    for x,z,h0,n in [(429,3,13,5),(490,101,14,4)]:
        f=Plane('z',z+2)
        cut(x,x+13*n,z,z+2,h0,h0+72)
        for j in range(n):
            u=x+j*13
            for floor in range(12):
                h=h0+floor*6
                f.box(u,u+13,h,h+1.74,-2,0,BRICK)
                f.box(u,u+13,h+5.19,h+6,-2,0,BRICK)
                for l,r in [(0,1),(4,5),(8,9),(12,13)]:
                    f.box(u+l,u+r,h+1.74,h+5.19,-2,0,BRICK)
                for left in [u+1,u+9]:
                    f.window(left,left+3,h+1.74,h+5.19,-.7,3)
                    f.box(left-.071,left+3.07,h+1.67,h+1.821,-.75,.21,SILL)
                    f.box(left,left+3,h+5.17,h+5.32,-.1,.143,ARCH)
                f.face(u+5,u+8,h+1.74,h+5.19,-1.76,LOUVER,.67)
                for i in range(5):
                    a=u+5+i*.702
                    f.box(a,a+.18,h+1.74,h+5.19,-.85,-.095,ARCH)
                for i in range(6):
                    y=h+1.74+i*.648
                    f.box(u+5,u+8,y,y+.167,-.64,-.013,BRICK)
                f.box(u+.055,u+.217,h,h+6,-.024,.186,ARCH)
            f.box(u,u+13,h0-.13,h0+.31,-2,.341,SILL)
            f.box(u,u+13,h0+71.72,h0+72.06,-2,.47,SLATE)
            f.box(u,u+13,h0+72.06,h0+72.321,-2,.54,SILL)

def teaching_edges():
    # Preserve the floor-to-floor heights of each step in the classroom wings.
    count=0
    for axis,k,sign,a,b,top in [('x',192,-1,72,97,39),('x',192,-1,123,148,33),
        ('x',192,-1,180,205,27),('x',366,1,33,72,39),('x',366,1,137,180,33),
        ('x',401,1,72,97,39),('x',401,1,123,148,33),('x',260,1,39,72,39),
        ('z',23,-1,319,353,39),('z',147,1,368,400,33),('z',72,-1,319,343,39),
        ('z',72,-1,369,391,39),('z',180,-1,194,248,27),
        ('z',72,-1,194,245,39),('z',147,1,194,246,33),('z',147,1,319,353,33),
        ('z',180,-1,319,353,33),('x',366,1,180,205,33)]:
        f=Plane(axis,k+(sign>0),sign)
        for h in range(15,top,6):
            row=V[h+13,128+a:128+b,k] if axis=='x' else V[h+13,128+k,a:b]
            for l,r in ranges(np.isin(row,[7,36,1]),a):
                if r-l<2 or not np.any(row[l-a:r-a]==7):continue
                if axis=='x':cut(k,k+1,l,r,h+2,h+5)
                else:cut(l,r,k,k+1,h+2,h+5)
                # The back of the reveal meets the same classroom floor as the original panes.
                f.window(l,r,h+2,h+5,-.475,max(2,round((r-l)/1.3)))
                f.box(l,r,h+1.95,h+2.14,-.55,.27,SILL)
                f.box(l,r,h+4.91,h+5.08,-.54,.28,SLATE)
                for p in [l,r-.14]:
                    f.box(p,p+.14,h+2,h+5,-.55,.164,STONE if h+6==top else ARCH)
                count+=1
            f.box(a,b,h+1.706,h+1.865,-.026,.091,ARCH)
        f.box(a,b,top-.127,top+.144,-.26,.88,SLATE)
        f.box(a,b,top+.11,top+.27,-.26,.971,SILL)
    print('perimeter window groups',count)

def cloisters():
    from architecture import arcade
    for x,sign,zs,closed in [
        (191,-1,[72,81],False),(191,-1,[86,95,102],False),
        (191,-1,[116,123,132,137,146],False),(191,-1,[153,162,171],False),
        (191,-1,[194,203],False),(403,1,[86,95,102,109,116,123,132,137,146],False),
        (368,1,[146,153,162,171,180],False),(368,1,[185,189,194,203],False)]:
        f=Plane('x',x,sign)
        l=x-2 if sign==1 else x
        p=[(v,v+2) for v in zs]
        a,b=zs[0],zs[-1]+2
        # Ground circulation stays on the original pier grid.
        cut(l,l+2,a,b,0,15)
        arcade(f,p,glazing=range(len(p)-1))
        f.box(a,b,14.46,15.026,-2,0,BRICK)
        f.box(a,b,14.66,14.96,-2.09,.27,SILL)
        f.box(a,b,-.092,.012,-2,.094,PAVING)
    # Across the return of the east wing, keep the lower wall and both corner piers.
    top=Plane('z',148)
    piers=[(366,368),(377,379),(384,385),(390,392),(401,403)]
    cut(368,401,146,148,8,15)
    arcade(top,piers,lower=False,glazing=range(4),floor=8.)
    top.box(368,401,14.46,15.025,-2,0,BRICK)
    top.box(368,401,14.66,14.96,-2.09,.27,SILL)

def exterior():
    residence()
    teaching_edges()
    cloisters()
