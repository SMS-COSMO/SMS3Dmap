"""Pack recurring furniture in 16-byte records and share one round-edged mesh."""
from itertools import product
from masonry import *

pieces=[]
class Furnish(Plane):
    def box(self,a,b,l,t,r,d,m,k=1.,back=True):
        start=len(quads)
        super().box(a,b,l,t,r,d,m,k,back)
        if not back or m not in (DESK,OAK,WALNUT,UPHOLSTERY,WHITE_METAL,IVORY,LINEN,STEEL,SLATE,RED,BLUE,BLACK):return
        # Keep floors, continuous shelf rails and structural members in the long-range mesh.
        if max(b-a,t-l,d-r)>3.54 or min(b-a,t-l,d-r)<.024:return
        softness=1.0 if m in (LINEN,UPHOLSTERY,IVORY) else .88 if min(b-a,d-r)<.14 else .52
        pieces.append((start,m,softness,k))

def template():
    # Vertex streams hold the octant and the local normal. Each edge gets a bevel
    # with interpolated normals. Corners use patches joining the three roundovers.
    stream=[]
    def v(p,i):
        return (*p,*(p[j] if i==j else 0 for j in range(3)))
    def face(a,b,c,d):
        stream.extend((a,b,c,a,c,d))
    for axis in range(3):
        u,w=(axis+1)%3,(axis+2)%3
        for sign in (-1,1):
            verts=[]
            for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                p=[0]*3
                p[axis],p[u],p[w]=sign,a,b
                verts.append(v(p,axis))
            face(*verts)
        for a,b in product((-1,1),repeat=2):
            p=[0]*3
            p[axis],p[u],p[w]=-1,a,b
            q=p.copy()
            q[axis]=1
            face(v(p,u),v(q,u),v(q,w),v(p,w))
    for p in product((-1,1),repeat=3):
        stream.extend([v(p,j) for j in range(3)])
    assert len(stream)==132
    return np.array(stream,'i1')

def write_instances(points):
    starts,m,soft,tone=np.array(pieces).T
    starts=starts.astype(int)
    idx=starts[:,None]+np.arange(6)
    p=points[idx].reshape(len(m),24,3)
    lo=p.min(1)
    hi=p.max(1)
    cell=np.floor(((lo+hi)*.5+[0,53,0])/[12,6,12]).astype(int)
    # The centre point fixes the storey. Room elements never straddle a storey.
    cells,ix,counts=np.unique(cell,axis=0,return_inverse=True,return_counts=True)
    order=ix.ravel().argsort(kind='stable')
    records=np.zeros((len(m),8),'<u2')
    for i,q in [(0,lo),(4,hi)]:
        scaled=np.rint((q-[0,-64,-128])*[96,128,128])
        assert scaled.min()>=0 and scaled.max()<65536
        records[:,i:i+3]=scaled
    records[:,3]=m
    records[:,7]=np.rint(soft*100)+256*np.rint(tone*128)
    assert np.all(records[:,4:7]>records[:,:3])
    table=[]
    offset=0
    for n in counts:
        ids=order[offset:offset+n]
        table.append(struct.pack('<I6f',n,*lo[ids].min(0),*hi[ids].max(0)))
        offset+=n
    raw=records[order].tobytes()
    (OUT/'joinery.bin').write_bytes(struct.pack('<II',len(raw),len(table))+b''.join(table)+template().tobytes()+raw)
    print('rounded parts',len(records),'cells',len(table),'bytes',len(raw))
    keep=np.ones(len(points),bool)
    keep[idx]=False
    return keep
