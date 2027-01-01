"""Continuous musculature from the shoulder girdle down to the digital pad."""
from surface import *
def sculpt(parts,bones,links,s,a,b,c,d,r,front,skin,cold,bare,hoof):
    axis=np.array([a,b,c,d])
    margin=max(.198,r*1.81)
    g=grid(axis.min(0)-[margin,margin,margin],axis.max(0)+[margin+.025,margin+.095,margin+.08],.017 if hoof else .0148 if cold else .0136)
    x,y,z=g
    f=1 if front else -1
    dr=r*(.775 if bare else 1.)
    # Deltoid, hamstring and patellar masses around a continuous core.
    field=rod(x,y,z,a,b,dr*1.074,dr*.63)
    for u in [-1,1]:
        p=a+[.234*s*dr,.034,-f*.269*dr*u]
        q=b+[-.075*s*dr,.029,f*.209*dr*u]
        field=union(field,rod(x,y,z,p,q,dr*.954,dr*.508),dr*.42)
    field=union(field,ell(x,y,z,a+[.19*dr*s,.061,.034*f],(dr*.99,dr*1.285,dr*1.121)),dr*.26)
    field=union(field,rod(x,y,z,b,c,dr*.681,dr*.297),dr*.289)
    field=union(field,ell(x,y,z,b+[.01*s,0,-.023*f],(dr*.731,dr*.842,dr*.671)),dr*.201)
    # Extensor bellies become fine longitudinal ridges on the distal half.
    for i in range(5):
        phi=.27+i*.643
        u=A([s*np.sin(phi),0,np.cos(phi)])
        p=b*.806+c*.194+u*dr*.541
        q=c*.958+b*.042+u*dr*.29
        field=union(field,rod(x,y,z,p,q,dr*(.261 if i%2 else .197),dr*.067),.012)
    field=union(field,rod(x,y,z,c,d,dr*.382,dr*.419),.033)
    field=union(field,ell(x,y,z,c+[.01*s,.01,-.018],(dr*.423,dr*.499,dr*.377)),dr*.258)
    if not hoof:
        field=union(field,ell(x,y,z,d+[0,-.019,.052],(.102,.061,.116)),.029)
        for k in range(4):
            offset=(k-1.5)*.045
            field=union(field,rod(x,y,z,d+[offset*.38,.014,.02],d+[offset,-.035,.131],.031,.033),.017)
    field+=.00222*np.cos(33*x+31*z)*np.sin(y*46+12*z)+.0012*np.sin(101*x+73*y)
    verts,n,tri=nets(g,field)
    # Weights follow the nearest projected segment rather than global height.
    q=verts[:,None,:]-axis[:-1]
    lines=np.diff(axis,axis=0)
    t=np.clip((q*lines).sum(2)/(lines*lines).sum(1),0,1)
    distance=np.linalg.norm(q-lines*t[...,None],axis=2)
    # Smooth at the flexion crease in the folded thigh.
    u=np.exp(-np.maximum(0,distance-distance.min(1)[:,None])/.028)
    phase=(u*(np.arange(3)+t)).sum(1)/u.sum(1)
    w=np.stack([1-np.clip((phase-k+.33)/.66,0,1) for k in [1,2,3]],1)
    weights=np.column_stack((w[:,0],np.diff(w,axis=1),1-w[:,2]))
    joints=np.tile([list(bones).index(a) for a in links],(len(verts),1))
    verts[:,1]=np.maximum(.002,verts[:,1])
    x,y,z=verts.T
    tangent=(x*.43+z*.84)*2.17
    uv=np.stack([tangent,y*1.53],1)
    tone=(.82+.17*np.cos(41*y+17*z+20*x)+.134*np.cos(z*44+24*x))[:,None]
    tint=tone*(A(skin)/255)**2.2
    if bare:
        lines=np.maximum(0,np.cos(91*x+17*y+42*z))**4
        tint+=lines[:,None]*[.046,.016,.008]
    section(parts,'hide',verts,n,tri,tint,uv,joints,weights)

