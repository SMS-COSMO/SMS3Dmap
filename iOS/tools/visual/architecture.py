"""Reconstruct the south axis of Shenzhen Middle School, Nigang campus."""
from masonry import *
from entrance import entrance,skylight
from trees import avenue_trees

def gable(f,a,b,base,shoulder,rise,width,r,d):
    # Concave haunches rise to a rounded crown. The thin coping follows the same section.
    x=(a+b)*.5
    top=[(a,shoulder)]
    for i in range(49):
        v=(i-24)/24
        top.append((x+v*width,shoulder+rise*(.5+.5*cos(pi*v))**1.54))
    top.append((b,shoulder))
    f.profile([(u,base) for u,y in top],top,r,d,BRICK)
    for low,high,off,mat in [(0,.13,.13,SLATE),(.13,.35,.23,SILL),(.35,.4,.26,PALE)]:
        f.profile([(u,y+low) for u,y in top],[(u,y+high) for u,y in top],r-off,d+off,mat)

def main_gate():
    cut(267,312,170,204,0,26)
    f=Plane('z',196)
    f.box(266.98,312.02,-.085,.014,-26,8,PAVING)
    for x in [278.1,281.2,297.8,300.9]:
        f.box(x-.073,x+.073,.012,.025,-26,8,SLATE)
    for h in (8.6,14.8):
        f.box(267,312,h,h+.52,-21.04,.04,STONE)
        f.box(267,312,h+.52,h+.64,-21.04,.04,PAVING)
    # Coffered soffit, dark steel splines and recessed ceiling lights.
    for z in [178.,182.,186.,190.,194.]:
        f.box(267,312,8.38,8.61,z-196.13,z-195.87,SILL)
        for x in (271.,277.,282.,289.5,297.,302.,308.):
            f.box(x-.71,x+.71,8.33,8.39,z-196.063,z-195.937,LAMP)
    for z in [181,189]:
        face=Plane('z',z)
        for x in [268,276,301,309]:
            face.plinth(x,x+2,0,8.6,0,2,3.7)
        for x in (278,301):
            w=Plane('x',x,1 if x==278 else -1)
            end=189 if z==181 else 194
            w.arch(z+2,end,4.55,min(2.79,(end-z-2)*.51),8.6,-1.94,-.045)
            if z==181:w.arch(177,181,4.55,2.02,8.6,-1.94,-.045)
    for z,sign in [(196,1),(175,-1)]:
        g=Plane('z',z,sign)
        for a,b in [(267,278),(301,312)]:
            if sign<0:
                jamb=269 if a==267 else 307
                g.box(a,jamb,0,9.24,-2,0,BRICK)
                g.box(jamb+3,b,0,9.24,-2,0,BRICK)
                g.box(jamb,jamb+3,4.3,9.24,-2,0,BRICK)
                g.window(jamb,jamb+3,0,4.3,-.75,2,True)
            else:
                g.box(a,b,0,9.24,-2,0,BRICK)
                g.box(a,b,0,.71,-2.08,.08,GRANITE)
            g.box(a,b,9.24,14.8,-2,0,BRICK)
            for i in range(3):
                g.box(a,b,9.65+i*.53,9.79+i*.53,-2.04,.054,SILL)
            for l,r in [(a+.56,a+1.32),(b-1.32,b-.56)]:
                g.box(l,r,9.25,17.94,0,.14,ARCH,.94)
            g.box(a,b,14.6,14.84,-2.06,.12,ARCH)
        for a,b in [(278,288.72),(290.28,301)]:
            g.arch(a,b,10.12,4.18,14.88,-1.95,0,BRICK,.38,32)
            g.rail(a,b,9.24,-.16,1.5)
        g.box(288.72,290.28,9.2,14.84,-1.95,0,BRICK)
        for a,b in [(277.94,278.12),(288.6,290.4),(300.88,301.06)]:
            g.box(a,b,10.05,10.32,-2,.11,SILL)
        gable(g,266.98,312.02,14.79,18.18,4.77,10.75,-2,.10)
        g.box(267,312,14.91,15.19,-2.06,.24,ARCH,.92)
        for h in (16.77,16.98):
            for a,b in [(267,278.5),(300.5,312)]:g.box(a,b,h,h+.078,.08,.15,STONE,.92)
        # Shallow glass pergola projecting from both sides of the bridge.
        g=Plane('z',195.03 if sign==1 else 177.97,sign)
        g.box(273,306,9.01,9.11,.05,7.32,GLAZE)
        for u,v in spans(273,306,26):
            g.box(u-.049,u+.049,8.78,9.24,.08,7.81,SILL)
            g.box(u-.075,u+.075,8.76,8.8,.08,7.81,STEEL)
        for i in (1.4,3.2,4.95,6.7):
            g.box(273,306,8.89,9.18,i,i+.105,STEEL)
        for a,b in [(272,278),(301,307)]:
            g.box(a,b,0,9.55,4.99,7.68,STONE)
            g.box(a-.12,b+.12,0,.64,4.91,7.82,GRANITE)
            g.box(a-.04,b+.04,.64,.82,4.94,7.75,SILL)
            l,r=(272,275) if a==272 else (304,307)
            g.box(l,r,.82,9.56,.04,5.02,STONE)
            g.box(l,r,0,.82,0,5.,GRANITE)
            g.box(a,b,8.61,9.5,.06,5.01,STONE)
            for h in (4.63,4.89):
                g.box(a-.045,b+.045,h,h+.085,5.65,7.73,SILL)
        g.arch(278,301,4.87,4.07,9.55,4.99,7.68,STONE,.0,64)
        # Raised light-coloured stone archivolt returns smoothly into both jambs.
        curve=lambda extra:[(289.5-(11.5+extra)*cos(i*pi/64),4.87+(4.07+extra)*sin(i*pi/64)) for i in range(65)]
        for i,j,h,mat in [(0,.105,.24,SLATE),(.105,.47,.31,SILL),(.47,.53,.34,PALE)]:
            g.profile(curve(i),curve(j),7.63,7.68+h,mat)
            for a,b in [(278-j,278-i),(301+i,301+j)]:
                g.box(a,b,.71,4.87,7.63,7.68+h,mat)
        g.box(271.91,307.09,9.55,9.74,5.54,7.89,SILL)
        g.box(271.77,307.23,9.74,9.85,5.44,7.98,SLATE)
        for u in [278.6,283.,288.,291.,296.,300.4]:
            g.box(u-.06,u+.06,8.715,8.777,.26,5.57,LAMP)
    # Vertical circulation cores. Leave all treads and landings behind the skin in place.
    for a in [260,312]:
        b=a+7
        cut(a,b,206,207,0,41)
        cut(a,a+1,196,206,0,41)
        cut(b-1,b,196,206,0,41)
        cut(a,b,194,206,39,41)
        t=Plane('z',207)
        t.box(a-.24,b+.24,38.84,39.1,-13.24,.24,SLATE)
        t.box(a-.36,b+.36,39.1,39.35,-13.36,.36,SILL)
        t.box(a-.2,b+.2,39.35,39.56,-13.2,.2,PALE)
        t.box(a,b,0,2,-1,0,BRICK)
        t.box(a,b,0,.73,-1,.09,GRANITE)
        for l,r in [(a,a+2.05),(b-2.05,b)]:
            t.box(l,r,2,38.84,-1,0,BRICK)
            t.box(l+.13,r-.13,2,38.73,0,.062,BRICK)
        t.box(a+2.05,b-2.05,35.96,38.84,-1,0,BRICK)
        t.window(a+2.05,b-2.05,2,35.96,-.30,3,high=False)
        for i in range(1,17):
            h=2+i*2
            t.box(a+2.06,b-2.06,h-.045,h+.045,-.4,-.13,STEEL)
            if i%3==0:t.box(a+2.05,b-2.05,h-.36,h-.12,-.48,-.23,LOUVER)
        for x,sign in [(a,-1),(b,1)]:
            w=Plane('x',x,sign)
            w.box(196,199,0,38.84,-1,0,BRICK)
            w.box(205.2,206,0,38.84,-1,0,BRICK)
            h=0
            for i in range(10):
                y=4.1+3.26*i
                w.box(199,205.2,h,y,-1,0,BRICK)
                w.window(199,205.2,y,y+1.08,-.275,4,high=False)
                w.box(198.9,205.3,y-.12,y,-.34,.11,SLATE)
                h=y+1.08
            w.box(199,205.2,h,38.84,-1,0,BRICK)
            w.box(196,206,0,.73,-1,.075,GRANITE)


def arcade(f,piers,lower=True,upper=True,glazing=(),floor=7.85,top=14.5):
    for a,b in piers:
        if lower:f.plinth(a,b,0,7.18,-2,0,3.75)
        if upper:
            f.box(a,b,floor,top,-2,0,BRICK)
            f.box(a-.105,b+.105,11.19,11.43,-2.09,.09,SILL)
            f.box(a-.034,b+.034,10.95,11.06,-2.033,.034,SILL)
            f.box(a-.04,b+.04,floor,floor+.22,-2.037,.06,ARCH)
    for i,((_,a),(b,_)) in enumerate(zip(piers,piers[1:])):
        if lower:
            rise=min(2.99,(b-a)*.53)
            f.arch(a,b,3.85,rise,7.18,-2,0,BRICK,.33,26)
        if upper:
            rise=min(2.66,(b-a)*.51)
            f.arch(a,b,11.4,rise,top,-2,0,BRICK,.38,28)
            if i in glazing:
                f.fanlight(a,b,11.4,rise,floor+.2,-.84,6 if b-a<6 else 8)
                f.box(a,b,floor,floor+.25,-2,.14,SILL)
            else:f.rail(a,b,floor,-.55)
    if lower:
        f.box(piers[0][0],piers[-1][1],7.18,floor,-2,0,BRICK)
        f.box(piers[0][0],piers[-1][1],7.39,7.54,-2.05,.105,ARCH)

def library():
    cut(260,319,95,97,0,19)
    f=Plane('z',97)
    f.box(260,319,-.052,.017,-2,.08,PAVING)
    bottom=[(260,262),(267,269),(278,280),(299,301),(310,312),(317,319)]
    upper=bottom[:3]+[(285,287),(292,294)]+bottom[3:]
    arcade(f,bottom[:3],upper=False)
    arcade(f,bottom[3:],upper=False)
    f.box(280,299,6,7.85,-2,0,BRICK)
    f.box(279.93,299.07,6,6.18,-2.1,.11,ARCH)
    f.box(278,301,7.4,7.54,-2.04,.096,ARCH)
    for x in range(281,299,2):f.box(x-.32,x+.32,5.955,6,-1.12,-.94,LAMP)
    arcade(f,upper,False,True,[2,3,4])
    gable(f,260,319,14.5,16.18,2.03,19.2,-2,0)
    f.box(260,319,14.97,15.14,-2.06,.083,ARCH)
    # Narrow fins and a recessed glazed screen behind the raised central parapet.
    for a,b in [(265,275),(304,314)]:
        f.box(a,b,15.85,16.12,-2.23,.16,SILL)
    # Splayed stair parapets. Two continuous inclines wrap the existing flights.
    for x,sign in [(268,1),(311,-1)]:
        w=Plane('x',x,sign)
        a=x-1 if sign==1 else x
        cut(a,a+1,100,120,0,18)
        for l,r in [(100,102),(118,120)]:
            w.plinth(l,r,0,15.9,-1,0,3.8)
            w.box(l-.1,r+.1,15.9,16.2,-1.1,.12,SILL)
        for floor in [0,4,8,12]:
            pts=[(102,floor+3.58),(109,floor+.11),(111,floor+.11),(118,floor+3.58)]
            if floor==0:
                # Access from the lawn is through the centre of the lowest flight.
                for u,v in [(102,107),(113,118)]:
                    heights=[(p,1.1+abs(p-110)*.322) for p in (u,v)]
                    w.profile([(u,0),(v,0)],heights,-.87,0,BRICK)
                    w.profile(heights,[(p,y+.18) for p,y in heights],-.94,.1,SILL)
                continue
            w.profile(pts,[(u,v+1.14) for u,v in pts],-.87,0,BRICK)
            w.profile([(u,v+1.14) for u,v in pts],[(u,v+1.29) for u,v in pts],-.94,.1,SILL)
            for j in [0,2]:
                (p,h),(q,k)=pts[j],pts[j+1]
                w.beam(p,h+1.84,q,k+1.84,.09,-.56,-.43,STEEL)
                for i in range(8):
                    y=h+(k-h)*i/7
                    w.box(p+i-.034,p+i+.034,y+1.24,y+1.85,-.53,-.45,STEEL)
            w.box(109,111,floor+1.885,floor+1.99,-.56,-.43,STEEL)

def classroom(f,a,b,start,levels,cap=True,spacing=5.45):
    n=max(1,round((b-a)/spacing))
    for level in range(levels):
        h=start+level*6
        penthouse=level==levels-1 and cap
        mat=STONE if penthouse else BRICK
        f.box(a,b,h,h+1.32,-1.83,0,mat)
        f.box(a,b,h+5.32,h+6,-1.83,0,mat)
        f.box(a,b,h+1.22,h+1.35,-1.23,.135,SLATE if penthouse else ARCH)
        f.box(a,b,h+5.31,h+5.4,-1.23,.12,SILL if penthouse else ARCH)
        for i,(u,v) in enumerate(spans(a,b,n)):
            thick=.48 if penthouse else .76
            l,r=u+thick*.5,v-thick*.5
            f.box(u,l,h+1.32,h+5.32,-1.83,.006,mat)
            f.box(r,v,h+1.32,h+5.32,-1.83,.006,mat)
            f.window(l,r,h+1.34,h+5.32,-.62,max(3,round((r-l)/1.25)))
            f.box(l,r,h+1.36,h+1.5,-.69,.19,SILL)
            f.box(l,r,h+5.05,h+5.3,-.6,-.21,LOUVER)
            f.box(l-.16,l+.023,h+1.37,h+5.27,-.16,.36,PALE if penthouse else ARCH)
            if i%3==1 and not penthouse:
                f.box(l,r,h+1.76,h+1.828,-.24,-.116,STEEL)
                f.box(l,r,h+2.04,h+2.106,-.24,-.116,STEEL)
    if cap:
        t=start+6*levels
        f.box(a-.1,b+.1,t-.22,t+.015,-2.16,.92,SLATE)
        f.box(a-.14,b+.14,t,t+.24,-2.2,1.18,SILL)
        f.box(a-.14,b+.14,t+.24,t+.38,-2.2,1.24,PALE)
        f.box(a,b,t-.81,t-.73,-.09,.43,SLATE)

def wings():
    for x,sign in [(262,1),(317,-1)]:
        west=x==262
        a=x-2 if west else x
        f=Plane('x',x,sign)
        cut(a,a+2,123,175,0,41)
        f.box(123,175,-.082,.009,-2,.11,PAVING)
        piers=[(123,125),(132,134),(137,139),(146,148),(153,155),(162,164),(171,173)]
        arcade(f,piers,glazing=[0,1,2,3,4,5])
        f.box(123,173,14.5,15,-2,0,BRICK)
        f.box(173,175,7.18,15,-2,-.14,BRICK)
        f.box(123,175,14.76,15.05,-2.1,.33,SILL)
        classroom(f,123,148,15,3,False)
        if west:
            classroom(f,148,175,15,3)
        else:
            # The open eastern terrace has double-height piers instead of classrooms.
            f.box(148,175,15,16,-1.11,0,BRICK)
            f.box(148,175,16,16.17,-1.31,.14,SILL)
            f.box(148,175,27,28,-1.98,-.73,BRICK)
            f.box(148,175,28,28.21,-2.08,-.54,SILL)
            for u,v in [(148,153),(155,162),(164,171),(173,175)]:
                for i,j in spans(u,v,3):
                    f.box(i,i+.3,15.71,27,-1.96,-.98,BRICK)
                f.rail(u,v,16.17,-.52,1.12)
            for z in [153,162,171]:
                f.box(z,z+2,15.71,27,-2,-.74,BRICK)
                f.box(z-.1,z+2.1,26.58,26.77,-2.1,-.62,SILL)
        gable(f,123,148,33,36.51,3.27,10.66,-2,0)
        # Glazed rooms behind the arcade. The door opening in the original map stays clear.
        inner=Plane('x',256 if west else 323,sign)
        j=255 if west else 323
        for u,v in ([(139,177),(179,181)] if west else [(138,175)]):
            cut(j,j+1,u,v,0,7)
            for p,q in spans(u,v,max(1,round((v-u)/6))):
                inner.window(p,q,0,5.64,-.29,4,True)
                inner.box(p,p+.22,0,6.79,-1,.08,GRANITE)
                inner.box(p,q,5.64,6.79,-1,0,LOUVER)
                inner.box(p+.64,q-.64,5.89,5.97,.035,.17,LAMP)
        # Front cloister before the tower.
        cut(a,a+2,207,224,0,18)
        piers=[(206.05,207),(212,214),(221,224)]
        arcade(f,piers,glazing=[0,1])
        f.box(207,224,14.5,16.96,-2,0,BRICK)
        f.box(206.95,224.1,16.96,17.27,-2.08,.19,SILL)
        f.box(207,224,-.08,.011,-2,.11,PAVING)

def teaching_blocks():
    # Keep original openings to stairs and roof gardens on the lower floor by
    # extracting just the wall spans that consist entirely of solid wall or glass.
    for z,sign,levels,limits in [
        (96,1,4,[(194,260),(319,400)]),
        (123,-1,3,[(194,216),(224,260),(319,341),(349,391)]),
        (204,1,3,[(194,260),(319,365)])]:
        f=Plane('z',z+(sign>0),sign)
        for a,b in limits:
            for level in range(levels):
                h=15+6*level
                wall=np.all(np.isin(V[h+12:h+15,z+128,a:b],[1,3,7,19,36]),axis=0)
                starts,ends=np.where(np.diff(np.r_[False,wall,False].astype(int))==1)[0],np.where(np.diff(np.r_[False,wall,False].astype(int))==-1)[0]
                for l,r in zip(starts+a,ends+a):
                    l,r=int(l),int(r)
                    if r-l<4:continue
                    cap=level==levels-1
                    cut(l,r,z,z+1,h,h+6+int(cap))
                    classroom(f,l,r,h,1,cap,5.92)
    for x,sign in [(262,1),(317,-1)]:
        a=x-2 if sign>0 else x
        f=Plane('x',x,sign)
        cut(a,a+2,95,97,19,21)
        f.box(95,97,18.64,21,-2,0,BRICK)
        cut(a,a+2,72,97,21,48)
        classroom(f,72,97,21,3,False,5.8)
        gable(f,72,97,39,42.54,2.97,11.,-2,0)
        for z in [72,95]:
            f.box(z,z+2,20.98,42.45,-.023,.34,BRICK)
            f.box(z-.02,z+2.02,42.45,42.72,-.15,.45,SILL)
        f.box(72,97,38.83,39.05,-.02,.14,ARCH)
    # Rounded low marker lights on the lawn. Footprint centres coincide with map blocks.
    for x in np.arange(282.5,297,2):
        cut(int(x),int(x)+1,149,150,0,1)
        f=Plane('z',149.5)
        f.box(x-.51,x+.51,-.09,.006,-.51,.51,PAVING)
        for a,b in spans(0,2*pi,16):
            for l,t,r,s,mat in [(0,.15,.36,.36,SLATE),(.15,.78,.32,.32,GRANITE),(.78,.96,.29,.29,LAMP),(.96,1.,.32,.32,SLATE),(1.,1.04,.32,0,SLATE)]:
                f.q((x+r*cos(a),l,r*sin(a)),(x+r*cos(b),l,r*sin(b)),
                    (x+s*cos(b),t,s*sin(b)),(x+s*cos(a),t,s*sin(a)),mat)

if __name__=='__main__':
    main_gate()
    library()
    wings()
    entrance()
    skylight()
    teaching_blocks()
    avenue_trees()
    from interiors import rooms
    rooms()
    from sports import recreation
    recreation()
    from perimeter import exterior
    exterior()
    from skyline import extensions
    extensions()
    write()

