"""The entrance pavilion, library skylight and pedestrian-scale fittings."""
from masonry import *

def inscription(f,text,x,y,size,depth,mat):
    # Build letters from the font bundled in this project, preserving counters in the glyphs.
    import sys
    sys.path.insert(0,str(ROOT/'build/py'))
    from fontTools.ttLib import TTFont
    from fontTools.pens.basePen import BasePen
    from shapely import Polygon,constrained_delaunay_triangles
    font=TTFont(ROOT/'Resources/freetype/simhei.ttf')
    glyphs=font.getGlyphSet()
    cmap=font.getBestCmap()
    scale=size/font['head'].unitsPerEm
    class Contours(BasePen):
        def _moveTo(self,pt):self.points=[pt]
        def _lineTo(self,pt):self.points.append(pt)
        def _qCurveToOne(self,p,q):
            s=self.points[-1]
            for i in range(1,5):
                t=i/4
                self.points.append(tuple((1-t)**2*a+2*t*(1-t)*b+t*t*c for a,b,c in zip(s,p,q)))
        def _closePath(self):
            if len(self.points)>=3:
                shape=Polygon(self.points).buffer(0)
                self.region=self.region.symmetric_difference(shape)
    for letter in text:
        pen=Contours(glyphs)
        pen.region=Polygon()
        glyph=glyphs[cmap[ord(letter)]]
        glyph.draw(pen)
        triangles=constrained_delaunay_triangles(pen.region)
        for tri in triangles.geoms:
            a,b,c,d=[(x+u*scale,y+v*scale,depth) for u,v in tri.exterior.coords]
            f.q(a,b,c,d,mat)
        x+=glyph.width*scale+size*.17

def entrance():
    cut(262,317,245,254,0,7)
    f=Plane('z',249)
    f.box(262,317,-.08,.022,-4,5,PAVING)
    for x in [254,317]:
        cut(x,x+8,254,255,0,18)
        a=x+2
        b=x+6
        f.box(x,x+8,0,.71,5,6,GRANITE)
        f.box(x,x+8,.71,6.47,5,6,BRICK)
        for l,r in [(x,a),(b,x+8)]:f.box(l,r,6.47,16.97,5,6,BRICK)
        f.window(a,b,6.47,15.6,5.51,4)
        f.box(a,b,15.59,16.97,5,6,BRICK)
        f.box(x-.15,x+8.15,16.97,17.28,4.84,6.18,SILL)
        for i in range(4):f.box(a,b,8.2+i*1.66,8.29+i*1.66,5.57,5.76,STEEL)
    for a,b in [(262,280),(299,317)]:
        west=a==262
        # cantilevered white canopy & dark recessed soffit.
        f.box(a-.34,b+.34,4.23,4.41,-4.15,4.21,SLATE)
        f.box(a-.52,b+.52,4.4,4.96,-4.21,4.44,SILL)
        f.box(a-.61,b+.61,4.96,5.05,-4.23,4.5,PALE)
        for i in range(13):
            d=-3.87+.62*i
            f.box(a+.13,b-.13,4.131,4.24,d,d+.22,WOOD,.85)
        for x in np.arange(a+.72,b-.2,2.08):
            f.box(x-.28,x+.28,4.11,4.16,3.03,3.19,LAMP)
        u,v=(277,280) if west else (299,302)
        f.box(u,v,0,4.24,-3.96,1,GRANITE)
        f.box(u-.05,v+.05,0,.39,-4,1.05,SLATE)
        f.box(u+.13,v-.13,.76,3.68,1,1.12,SLATE)
        for t in np.arange(u+.24,v-.19,.175):
            f.box(t,t+.054,.82,3.6,1.09,1.18,BRONZE,.7)
        # Faceted corner glazing follows the original guardroom footprint.
        edge=262 if west else 317
        sign=1 if west else -1
        stations=[(0,3.63),(1.6,3.61),(3.2,2.84),(4.8,2.04),(6.4,1.24),(8.,-.01),(9.6,-.57)]
        def corner(k,h,offset=0):
            return (edge+sign*k,h,stations[round(k/1.6)][1]+offset)
        for i in range(6):
            k=i*1.6
            for lo,hi,mat in [(0,.52,GRANITE),(.52,3.35,GLASS),(3.35,4.22,LOUVER)]:
                f.q(corner(k,lo),corner(k+1.6,lo),corner(k+1.6,hi),corner(k,hi),mat)
            x=edge+sign*k
            d=corner(k,0)[2]
            f.box(x-.07,x+.07,.45,4.15,d-.15,d+.12,STEEL)
            for h in [.53,1.21,3.27]:
                f.q(corner(k,h,.06),corner(k+1.6,h,.06),corner(k+1.6,h+.082,.06),corner(k,h+.082,.06),STEEL)
        side=Plane('x',edge+sign*9.6,sign)
        side.window(245,248.55,0,4.22,0,2,True)
        for l,r in [(0,6),(7,9.6)]:
            f.box(min(edge+l*sign,edge+r*sign),max(edge+l*sign,edge+r*sign),0,4.24,-4,-3.72,BRICK)
        f.box(min(edge+6*sign,edge+7*sign),max(edge+6*sign,edge+7*sign),2,4.24,-4,-3.72,BRICK)
        for x in [edge+sign*11.5,edge+sign*13.5]:
            f.box(x-.16,x+.16,0,1.18,-.95,-.1,SLATE)
            f.box(x-.17,x+.17,1.18,1.24,-.95,-.1,GLAZE)
    # Leave the centre of the original retractable gate clear.
    for l,r in [(280,289),(290,299)]:
        f.box(l,r,0,.052,-.65,-.25,SLATE)
        for x,b in spans(l,r,9):
            for y in [0,.1]:
                f.box(x,x+.075,.07,1.89,-.61+y,-.55+y,STEEL)
            f.beam(x,.22,b,1.46,.067,-.53,-.47,SLATE)
            f.beam(b,.22,x,1.46,.067,-.45,-.39,SLATE)
            f.box(x-.038,x+.105,.013,.185,-.67,-.31,STEEL)
        f.box(l,r,.24,.34,-.62,-.38,STEEL)
        f.box(l,r,1.55,1.66,-.62,-.38,SLATE)
        f.box(l,r,1.85,1.92,-.62,-.38,BRONZE)
    for x in [288.74,290.12]:
        f.box(x,x+.146,0,2.01,-.67,-.3,STEEL)
        f.box(x,x+.146,1.68,1.77,-.31,-.26,LAMP)
    class Plaque(Plane):
        def q(self,a,b,c,d,m,k=1.):
            def tilt(p):return (p[0],p[1],p[2]+.44-.5*(p[0]-262))
            super().q(tilt(a),tilt(b),tilt(c),tilt(d),m,k)
    panel=Plaque('z',253)
    panel.box(263.6,269.46,0,1.81,.044,.19,GRANITE)
    panel.box(263.55,269.51,1.81,1.94,.037,.24,SLATE)
    panel.box(263.74,269.32,.12,1.66,.19,.22,STEEL)
    inscription(panel,'深圳中学',263.98,.49,1.14,.268,LETTER)

def skylight():
    # A continuous steel and glass segmental vault replaces stacked white cubes.
    cut(288,291,97,98,14,17)
    cut(278,301,73,96,18,28)
    f=Plane('z',96)
    def arc(extra=0):
        return [(278+23*i/36,19.83+4.88*(1-((i-18)/18)**2)+extra) for i in range(37)]
    for z in np.linspace(-22.94,-.25,11):
        f.profile(arc(-.26),arc(.05),z,z+.14,SILL)
    for i,(a,b) in enumerate(zip(arc(),arc()[1:])):
        f.q((*a,-22.93),(*b,-22.93),(*b,-.24),(*a,-.24),GLAZE)
        if i%2==0:
            f.box(a[0]-.036,a[0]+.036,a[1]-.06,a[1]+.13,-23.05,-.11,STEEL)
    for x in [278.5,300.5]:
        f.box(x-.54,x+.54,19.39,19.99,-23.1,-.13,SILL)
        for z in (-22.92,-14.8,-8.,-.59):
            f.box(x-.245,x+.245,15.68,19.64,z-.225,z+.225,SLATE)
    for x in [275.5,303.5]:
        for z in [110.5,127.5]:lantern(x,z,6)
    for x,z in [(270.5,205.5),(308.5,205.5),(268.5,218.5),(310.5,218.5),(268.5,234.5),(310.5,234.5),(268.5,240.5),(310.5,240.5)]:
        lantern(x,z,4)

def lantern(x,z,h):
    i,j=int(x),int(z)
    cut(i-1,i+2,j-1,j+2,0,h+1)
    # Tapered metal posts and a frosted ring with a floating disc.
    f=Plane('z',z)
    f.box(x-.48,x+.48,-.05,.026,-.48,.48,PAVING)
    profile=[(0,.247),(.17,.247),(.2,.153),(.69,.153),(.8,.096),(h-.71,.066),
             (h-.59,.27),(h-.53,.49),(h-.42,.49),(h-.42,.394),(h-.18,.394),
             (h-.18,.56),(h-.09,.56),(h,.18),(h,0)]
    for k,((lo,r),(hi,s)) in enumerate(zip(profile,profile[1:])):
        for a,b in spans(0,2*pi,12):
            f.q((x+r*cos(a),lo,r*sin(a)),(x+r*cos(b),lo,r*sin(b)),
                (x+s*cos(b),hi,s*sin(b)),(x+s*cos(a),hi,s*sin(a)),LAMP if k==9 else BRONZE if k in (2,6,11) else STEEL)
