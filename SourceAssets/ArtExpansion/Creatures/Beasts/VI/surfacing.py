"""UV iris, directional guard hair and individual dermal scutes."""
import numpy as np
from body import species
def unit(x):return x/np.maximum(np.linalg.norm(x,axis=-1,keepdims=True),1e-9)
def iris(name,N):
    y,x=(np.indices((N,N))/N-.5)/.49
    r=np.hypot(x,y);a=np.arctan2(y,x)
    base=dict(ThornbackCat=(177,207,49),AshenRidgeback=(198,181,159),SkullHound=(151,198,229),CoalWhelp=(255,112,13),BrambleHound=(249,123,17),OssuaryHound=(239,235,201),SkullCrawler=(123,211,229),HornedToad=(211,117,29)).get(name,(255,149,17))
    narrow=name in ('ThornbackCat','IronhideMonitor','BrambleHound')
    pupil=np.hypot(x*(5 if narrow else 1),y*(.82 if narrow else 1))-(.54 if narrow else .413)
    ray=.98+.14*np.sin(57*a+7*r)+.11*np.cos(34*a-11*r)+.065*np.sin(131*a+3*r)
    c=np.clip(pupil*38,0,1)*np.clip((.917-r)*5,0,1)*ray*(.887-.413*r)
    return np.array(base)*c[...,None]+np.array([226,244,255])*(.027+np.exp(-((x-.28)**2+(y-.41)**2)*122))[...,None]
def paint(name,parts,bones):
    h,w,d,_,_,_,_,s=species[name]
    rept=name in ('HornedToad','IronhideMonitor')
    bone=name in ('SkullHound','OssuaryHound','SkullCrawler')
    rng=np.random.default_rng(698)
    for m,group in parts.items():
        if m=='eye':continue
        for (p,n,uv,c,j,k),f in group:
            x,y,z=(p/s).T
            freckle=np.sin(56*x-25*y)*np.cos(79*z+14*x)
            ridge=.17*np.sin(19*y+5*z+8*x)+.13*np.cos(33*x-31*z)+.1*freckle
            c*=((1+ridge)*(.74+.3*np.clip((y-.08)/h,0,1)+.22*n[:,1]))[:,None]
            if m=='hide':
                c*=1+.47*np.maximum(0,-n[:,1:2])
                if name=='ThornbackCat':
                    c*=(1-.71*np.clip(4*np.cos(z*42+np.sin(y*16)+abs(x)*14+freckle*.4)-2,0,1))[:,None]
                if rept:
                    c*=1+.76*np.clip((h*.76-y)*10,0,1)[:,None]
                    c*=1+.6*np.maximum(0,freckle[:,None])
                if name=='MoorlandBull':
                    c*=1+.75*(np.exp(-((x+.007*np.sin(y*39))/.07)**2)*np.clip((z-.72)*9,0,1))[:,None]
            if m=='hide' and not rept:
                line=z+.501*y-.618+.008*np.sin(y*63)+.014*np.cos(z*62)
                cuts=(np.exp(-((line-.064)/.017)**2)+np.exp(-((line+.013)/.014)**2))*np.clip((abs(x)-w*.71)*12,0,1)
                c+=cuts[:,None]*[.064,.006,.004]*np.clip((y[:,None]-.27)*4,0,1)
                if name=='AshenRidgeback':c*=1.023
                if name=='ThornbackCat':c*=1-.622*np.clip(np.sin(27*z+3*np.sin(7*y)+x*4)*2-.21,0,1)[:,None]
                if name in ('CoalWhelp','BrambleHound'):c*=np.array([.783,.823,.888])
            if m=='bone':c*=.647+.114*np.sin(y*53+z*12)[:,None]
            np.clip(c,0,1,out=c)
    attrs,faces=zip(*parts['hide'])
    p,n,uv,c,j,k=[np.concatenate(x) for x in zip(*attrs)]
    f=np.concatenate([z+off for z,off in zip(faces,np.cumsum([0]+[len(q[0]) for q in attrs]))])
    a,b,e=p[f].transpose(1,0,2)
    area=np.linalg.norm(np.cross(b-a,e-a),axis=1)
    x,y,z=(a/s).T
    area*=(z<bones['head'][1][2]/s-.007)*(y>.098)
    area*=~np.isin(j[f[:,0],0],[5,6])
    if not rept:
        area*=(.16+np.clip((y/h-.668)*3,0,1))
        if name in ('BrambleHound','BriarBoar','AshenRidgeback','CoalWhelp','ThornbackCat'):
            area*=(z<.491)|(y<h+.109)|(abs(x)<.107)
    M=3480 if rept else 2750 if bone else 26300 if name in ('MoorlandBull','BriarBoar','BrambleHound') else 26800
    # Sample directly on the unified head skin, omitting the separate inner ears.
    if not bone:
        head_mask=(j[f[:,0],0]==5)&(np.linalg.norm(n[f[:,0]],axis=1)>.81)
        # Large facial patch spans many more contiguous vertices than the ear detail.
        offset=0
        for data,faces in parts['hide']:
            if len(data[0])>9500 and data[4][0,0]==5:
                sel=(f[:,0]>=offset)&(f[:,0]<offset+len(data[0]))
                base=bones['head'][1]/s
                mask=(z<base[2]+.142)|(y>base[1]+.127)
                if rept:mask=(z<base[2]+.132)|(y>base[1]+.115)
                area[sel&mask]=np.linalg.norm(np.cross(b[sel&mask]-a[sel&mask],e[sel&mask]-a[sel&mask]),axis=1)*2.01
            offset+=len(data[0])
    tri=f[rng.choice(len(f),M,p=area/area.sum())]
    bary=rng.dirichlet([1.,1.,1.],M)
    def interp(q):return (q[tri]*bary[...,None]).sum(1)
    P=interp(p);N=unit(interp(n));C=interp(c);nearest=tri[np.arange(M),bary.argmax(1)]
    x,y,z=(P/s).T
    L=rng.uniform(.61,1.42,(M,1))
    D=unit(np.column_stack([x*.51,-.67+N[:,1]*.41,-np.clip(y/h,.11,1.)])+rng.normal(size=P.shape)*.129)
    U=unit(np.cross(N,D));V=unit(np.cross(U,N))
    pos=[];norm=[];tex=[];color=[];F=[]
    if rept:
        R=s*np.where(j[nearest,:1]==5,.51,1.)*(.013 if name=='IronhideMonitor' else .027)*L
        for a,(q,t) in enumerate([(1,-.25),(.894,.154),(.39,.641),(.02,.74)]):
            for i in range(6):
                ang=i*np.pi/3
                O=V*np.cos(ang)*1.316+U*np.sin(ang)
                pos.append(P+R*(q*O+t*N+.483*t*V))
                norm.append(unit(N+O*q*1.07))
                tex.append(np.broadcast_to([.5+.29*q*np.cos(ang),.5+.29*q*np.sin(ang)],(M,2)))
                color.append(C*(.56+.413*a)*L)
                if a:
                    u=(a-1)*6+i;v=(a-1)*6+(i+1)%6
                    F.extend([(u,v,u+6),(u+6,v,v+6)])
    else:
        mana=np.clip((z+.32)*3,0,1)*np.clip((y-h*.74)*3,0,1)[:,None].ravel()
        R=s*(.036 if name=='ThornbackCat' or bone else .082)*L*(.68+mana[:,None]*1.12)
        if name in ('MoorlandBull','AshenRidgeback','CoalWhelp','BriarBoar','BrambleHound'):
            R*=.156+.739*np.clip((y[:,None]-h*.828)*5,0,1)
        if name=='AshenRidgeback':
            R*=.205+1.19*np.exp(-(x[:,None]/.104)**2)
        if name=='BrambleHound':
            R*=.53+.514*np.clip((y[:,None]-.736)*6,0,1)
        if name=='CoalWhelp':
            C*=np.array([1.29,.897,.807])
        R*=np.where(j[nearest,:1]==5,.425,1.)
        R*=np.clip((y[:,None]-.05)*4,.25,1)
        shade=rng.uniform(.53,1.38,(M,1))
        uv0=rng.random((M,2))
        for a,(q,t) in enumerate([(.019,0),(.026,.32),(.012,.684),(.001,1)]):
            for side in [-1,1]:
                pos.append(P+R*(V*t+U*q*side+N*(-.082+.514*t-.122*t*t)))
                norm.append(unit(N+side*.267*U-.071*t*V))
                tex.append(uv0+[side*.023,t*.397])
                color.append(C*shade*(.51+.89*t))
            if a:
                i=(a-1)*2;F.extend([(i,i+2,i+1),(i+1,i+2,i+3)])
    K=len(pos)
    arrays=[np.stack(v,1).reshape(-1,v[0].shape[-1]) for v in (pos,norm,tex,color)]
    arrays.extend(np.repeat(q[nearest],K,0) for q in (j,k))
    arrays[3]=arrays[3].clip(0,1)
    ix=(np.array(F)[None]+np.arange(M)[:,None,None]*K).reshape(-1,3)
    parts.setdefault('hide' if rept else 'hair',[]).append((arrays,ix))


