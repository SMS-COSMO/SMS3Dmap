"""Bake sub-block contacts into a single-channel floor atlas. Addresses match CampusArchitecture.frag."""
from masonry import *
from scipy.ndimage import gaussian_filter

atlas=np.zeros((2048,2048),np.float32)

def stamp(start,h,x,z,w,d,u,v,s):
    pts=np.array(quads[start:],dtype=np.float32)
    pts[:,:,1]+=53.-h
    lo=pts.min(1)
    hi=pts.max(1)
    patch=np.zeros((round(d*s),round(w*s)),np.float32)
    sections=[]
    for ceiling,radius,weight in [(.14,.085,.43),(.72,.226,.26),(1.58,.475,.31)]:
        occ=np.zeros_like(patch)
        for (l,y,b),(r,t,e) in zip(lo,hi):
            if y>ceiling or t<.045 or t>2.21 and y>1 or r-l>w*.94 and e-b>d*.94:continue
            x0,x1=max(0,int((l-x)*s)),min(patch.shape[1],int((r-x)*s)+1)
            z0,z1=max(0,int((b-z)*s)),min(patch.shape[0],int((e-z)*s)+1)
            if x1>x0 and z1>z0:occ[z0:z1,x0:x1]=1
        patch+=weight*gaussian_filter(occ,radius*s)
    row,col=np.indices(patch.shape,dtype=np.float32)
    edge=np.minimum(np.minimum(row,patch.shape[0]-row),np.minimum(col,patch.shape[1]-col))
    patch+=.45*np.exp(-edge/(s*.28))
    atlas[v:v+patch.shape[0],u:u+patch.shape[1]]=np.maximum(atlas[v:v+patch.shape[0],u:u+patch.shape[1]],patch)

def save():
    data=np.rint(np.clip(atlas,0,1)*255).astype('u1')
    assert data.max()>125
    (OUT/'contact.z').write_bytes(zlib.compress(data.tobytes(),7))
