"""One vertex per mixed-sign voxel, averaged edge intersections and consistent winding."""
import numpy as np
A=np.array
def unit(a):return a/np.maximum(1e-10,np.linalg.norm(a,axis=-1,keepdims=True))
def grid(lo,hi,step):return tuple(np.ix_(*[np.arange(a,b,step,dtype='f') for a,b in zip(lo,hi)]))
def nets(g,d):
    # Require a full layer of exterior cells at all borders.
    d=np.asarray(d,dtype='f')
    assert all(np.take(d,[0,-1],axis=i).min()>0 for i in range(3))
    inside=d<0
    active=np.zeros_like(inside)
    edges=[]
    for k in range(3):
        a,b=np.roll(np.eye(3,dtype='i'),-k,axis=0)[1:]
        index=np.stack(np.where(inside!=np.roll(inside,-1,axis=k)),1)
        cells=index[:,None,:]-A([[0]*3,a,a+b,b])[None,:,:]
        active[tuple(cells.reshape(-1,3).T)]=True
        edges.append((index,cells))
    ids=np.cumsum(active.reshape(-1)).reshape(d.shape)-1
    n=active.sum()
    v=np.zeros((n,3))
    counts=np.zeros((n,1))
    f=[]
    for k,(index,cells) in enumerate(edges):
        q=ids[tuple(cells.transpose(2,0,1))]
        i=tuple(index.T)
        d0=d[i];d1=np.roll(d,-1,axis=k)[i]
        pts=index.astype('f')
        pts[:,k]+=d0/(d0-d1)
        for j in range(4):
            np.add.at(v,q[:,j],pts)
            np.add.at(counts,q[:,j],1)
        q[d0>0]=q[d0>0,::-1]
        f.extend([q[:,[0,1,2]],q[:,[2,3,0]]])
    v/=counts
    f=np.concatenate(f,0)
    starts=A([a.min() for a in g])
    steps=A([a.reshape(-1)[1]-a.min() for a in g])
    v=v*steps+starts
    va,vb,vc=v[f].transpose(1,0,2)
    tri=np.cross(vb-va,vc-va)
    N=np.zeros_like(v)
    for k in range(3):np.add.at(N,f[:,k],tri)
    assert np.linalg.norm(N,axis=1).min()>1e-12
    return v,unit(N),f

def union(a,b,k):
    h=np.maximum(k-abs(a-b),0)
    return np.minimum(a,b)-h*h*(.25/k)
def cut(a,b,k):return -union(-a,b,k)
def ell(x,y,z,c,r):
    xx,yy,zz=c;a,b,d=r
    return (np.sqrt(((x-xx)/a)**2+((y-yy)/b)**2+((z-zz)/d)**2)-1)*min(r)
def rod(x,y,z,a,b,r,w=None):
    dx,dy,dz=A(b)-a
    X=x-a[0];Y=y-a[1];Z=z-a[2]
    t=np.clip((dx*X+dy*Y+dz*Z)/(dx*dx+dy*dy+dz*dz),0,1)
    return np.sqrt((X-t*dx)**2+(Y-t*dy)**2+(Z-t*dz)**2)-r-(0 if w is None else (w-r)*t)
def section(parts,mat,v,n,f,c,uv,j,w):
    parts.setdefault(mat,[]).append(([v,n,uv,np.clip(c,0,1),j,w],f))
def mapped(parts,mat,v,n,f,c,uv,joint):
    section(parts,mat,v,n,f,c,uv,np.tile([joint,0,0,0],(len(v),1)),np.tile([1.,0,0,0],(len(v),1)))

