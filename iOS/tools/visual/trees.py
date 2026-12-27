"""Tapered trunks, roots and bifurcated branches targeting the original campus tree crowns."""
from masonry import *
BARK=16
TURF=17
rng=np.random.default_rng(82423)

def tapered(points,radii,n):
    pts=np.array(points)
    rings=[]
    for j,(p,r) in enumerate(zip(pts,radii)):
        direction=pts[min(j+1,len(pts)-1)]-pts[max(j-1,0)]
        direction/=np.linalg.norm(direction)
        u=np.cross(direction,[1.,.0,.0])
        u/=np.linalg.norm(u)
        v=np.cross(direction,u)
        ring=[]
        for i in range(n):
            angle=i*2*pi/n
            q=p+(u*cos(angle)+v*sin(angle))*r*(.94+.08*sin(angle*4.+.4*j))
            ring.append((q[0],q[1]-53,q[2]))
        rings.append(ring)
    for p,q in zip(rings,rings[1:]):
        for i in range(n):
            quads.append([p[i-1],p[i],q[i],q[i-1]])
            attributes.append((BARK,.93+.10*cos(2*pi*i/n),0))

def avenue_trees():
    log=np.isin(V,[24,43])
    from scipy.ndimage import label
    components,_=label(log,np.ones((3,3,3),int))
    ground=[]
    chosen=set()
    for h in range(0,18):
        roots=log[h+10]&log[h+11]&~log[h+9]&(V[h+9]!=0)
        for row,col in zip(*np.where(roots)):
            x,z=int(col),int(row)-128
            if x<5 or x>602 or z< -123 or z>266:continue
            leaves=np.argwhere(np.isin(V[h+13:h+23,row-4:row+5,x-4:x+5],[21,22,23,44]))
            if len(leaves)<4:continue
            chosen.add(components[h+10,row,col])
            ground.append((x,z,h,leaves))
    for y,row,x in zip(*np.where(np.isin(components,list(chosen)))):
        cut(int(x),int(x)+1,int(row)-128,int(row)-127,int(y)-10,int(y)-9)
    for x,z,h,rows in ground:
        f=Plane('z',z+.5)
        f.box(x-.01,x+1.01,h-.063,h+.012,-.51,.51,TURF)
        # Pick actual points in the canopy, biased toward the outer edges.
        crown=rows[:,[2,0,1]]+np.array([x-3.5,h+3.5,z-3.5])
        cx,cz=x+.5,z+.5
        top=np.array([cx,np.percentile(crown[:,1],69),cz])
        root=np.array([cx,h+.015,cz])
        bend=(top-root)*.43+root+[rng.uniform(-.17,.17),.0,rng.uniform(-.17,.17)]
        fork=top*.70+root*.30
        fork[0]+=rng.uniform(-.32,.32)
        fork[2]+=rng.uniform(-.32,.32)
        tapered([root,root+[0,.42,0],bend,fork,top],[.53,.364,.249,.172,.044],8)
        begin=len(quads)
        for j in range(5):
            az=j*2.4+x*.74+z
            offset=np.array([cos(az),0,sin(az)])
            tapered([root+[0,.76,0],root+.419*offset+[0,.113,0],root+.86*offset-[0,.052,0]],
                    [.16,.14,.036],4)
        near_only.append((begin,len(quads)))
        for i in range(4):
            a=i*2.4+rng.uniform(-.2,.2)
            delta=np.array([cos(a),0,sin(a)])
            where=top+delta*2.87+[0.,rng.uniform(-1.5,.8),0.]
            target=crown[np.linalg.norm(crown-where,axis=1).argmin()]
            start=bend*(.19*i)+fork*(1.-.19*i)
            if np.linalg.norm(target-start)<.55:continue
            elbow=target*.49+start*.51+delta*.25-[0.,.26,0.]
            tapered([start,elbow,target],[.139,.087,.023],5)
            tip=crown[np.linalg.norm(crown-(elbow+delta+[-delta[2]*1.13,1.,delta[0]*1.13]),axis=1).argmin()]
            if np.linalg.norm(tip-elbow)>.3:tapered([elbow,tip],[.075,.021],4)
    print('tapered tree trunks',len(ground))
