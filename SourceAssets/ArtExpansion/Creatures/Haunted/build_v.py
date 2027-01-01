"""Fifth bind sculpt and local visibility pass. Run with one roster key."""
from pathlib import Path
import sys
import numpy as np
from math import sin,cos,pi
A=np.array

def fifth(role,kin,parts,bones,loft,stripe,spur,r,scale):
    names=list(bones)
    H,J,C,P,K='head','jaw','chest','hips','neck'
    head=bones[H][1]/scale
    def sections():
        for m,items in parts.items():
            for d,f in items:yield m,names[d[4][0,0]],d,f
    for m,b,d,f in sections():
        d[0]/=scale
        d[1]*=scale
    def delete(test):
        for m in list(parts):
            keep=[(d,f) for d,f in parts[m] if not test(m,names[d[4][0,0]],d[0])]
            if keep:parts[m]=keep
    if role=='GraveyardRevenant':
        delete(lambda m,b,v:m=='hair' and b in (H,K,C) and v[:,1].min()<1.9 and r(0,1)<.77)
    if role=='MarchingAxeman':
        delete(lambda m,b,v:b.startswith('f') and m in ('bone','steel') and v[:,1].max()>2.28 and v[:,1].min()>1.97 and np.ptp(v[:,0])<.37)
    if role=='HoodedScytheRevenant':
        delete(lambda m,b,v:m=='hair' and b==H and v[:,1].max()>2.14)
    for m,b,d,f in sections():
        x,y,z=d[0].T
        if role=='AntleredForestHorror' and b==H:
            h=np.clip((y-2.49)*3.6,0,1)
            x*=1+.39*h
            y+=.14*np.maximum(abs(x)-.8,0)
        if role=='AntleredLord' and b in (C,K) and m=='hair':
            x*=1.19
            y+=np.maximum(y-1.84,0)*.22
        if role=='MossboundElkHorror' and y.max()>2.64 and m=='bone':
            d[3]*=[.47,.54,.36]
        if role=='ChainedPaleGhoul' and b.startswith(('fr_','fl_','digit')):
            h=np.clip((1.58-y)/.62,0,1)
            x+=np.sign(x)*h*(abs(x)-.956)*.41
            z+=h*(.218+.23*(z-.36))
            y-=h*.203
        if role=='GraveyardRevenant' and m=='hair' and b in (H,K,C):
            x+=np.sign(x)*np.clip((2.09-y)*.38,0,.193)
        if role in ('WingedGargoyle','LanternImp') and b in (H,J):
            t=np.clip((z-head[2]-.093)*4,0,1)
            x*=1-t*(.31 if role=='WingedGargoyle' else .255)
            y-=t**1.45*(.101 if role=='WingedGargoyle' else .018)
            z+=t*(.108 if role=='WingedGargoyle' else -.043)
            if role=='LanternImp' and m=='hide':
                d[0]+=d[1]*(.005*t*np.cos(192*y+59*abs(x)))[:,None]
        if role=='VeiledRuinWraith' and b in (H,J):
            if m=='bone':d[3]*=[.44,.47,.49]
            z-=np.clip((z-.54)*.47,0,.063)
        if role=='ForestSorcerer' and m in ('hair','hide') and b in (P,'spine',C):
            x+=np.tanh(x*51)*np.clip((1.26-y)*.25,0,.166)*np.clip(z*3,0,1)
        if role=='VesperFlight' and b.startswith('wing_'):
            s=np.sign(x.mean())
            # Retain the wing root while scalloping the fanned rays at their distal ends.
            if len(x)==72 and m=='hide':
                u=np.linspace(0,1,9).repeat(8)
                delta=.119*np.cos(2*pi*(abs(x[-1])-.606)/.606)
                y-=u**2*delta
                z-=u**2*(.08+delta*.71)
            x+=s*np.maximum(abs(x)-.31,0)*.193
    # A curved panel with independent front and back, stitched edge and vertex patina.
    def panel(b,m,col,fn,n=24,k=12,hem=True):
        rows=np.array([[fn(i/n,j/k) for i in range(n+1)] for j in range(k+1)])
        v=rows.reshape(-1,3)
        normal=np.cross(np.gradient(rows,axis=1),np.gradient(rows,axis=0)).reshape(-1,3)
        normal/=np.maximum(1e-8,np.linalg.norm(normal,axis=1,keepdims=True))
        uv=np.indices((k+1,n+1)).reshape(2,-1).T[:,::-1]/[n,k]
        color=(A(col)/255)**2.2*(.62+.31*uv[:,1:]+.07*np.sin(v[:,1:2]*69+v[:,2:3]*24))
        idx=np.arange(len(v)).reshape(k+1,n+1)[:-1,:-1].reshape(-1,1)
        tris=(idx+[0,1,n+1,1,n+2,n+1]).reshape(-1,3)
        j=np.zeros((len(v),4),dtype='H');j[:,0]=names.index(b)
        w=np.zeros(j.shape);w[:,0]=1
        for s in (1,-1):
            parts.setdefault(m,[]).append(([v+s*.0017*normal,s*normal,uv.copy(),color.copy(),j,w],tris if s>0 else tris[:,::-1]))
        if hem:
            loft(b,(132,113,92) if m=='steel' else (92,71,61),[(*p,.008) for p in rows[-1]],7,2,m)
    for s,l in [(-1,'l'),(1,'r')]:
        a='f'+l+'_upper'
        if kin=='Hart':
            if role=='AntleredLord':
                loft([C,K,K,H],(63,48,39),[(s*.48,2.107,.174,0),(s*.355,2.253,.096,.198),(s*.229,2.341,.169,.203),(s*.142,2.37,.34,.161),(s*.09,2.321,.523,0)],24,4)
            if role=='MossboundElkHorror':
                for i in range(64):
                    u=r(.30,.78);gap=r(.08,.293);drop=r(.108,.318);y=2.835+.32*(u-.34)
                    loft(H,(r(54,92),r(71,94),39),[(s*u,y,.466,0),(s*(u+.022),y-.055,.49,.014),(s*(u+gap*.5),y-drop,.52,.009),(s*(u+gap*.84),y-drop*.68,.493,.008),(s*(u+gap),y+.037,.46,0)],6,3,'hair')
            upper='b'+l+'_upper';lower='b'+l+'_lower'
            for i in range(126 if role=='AntleredHorror' else 55):
                u=r(-1.23,1.23);h=r(.04,.94);p=bones[upper][1]/scale*(1-h)+bones[lower][1]/scale*h
                side=A([s*cos(u),0,sin(u)]);end=r(.16,.36)
                loft([upper,lower] if h>.47 else upper,(r(43,82),42+i%21,37),[(*p,0),(*(p+.131*side),.026),(*(p+.173*side-[0,.081,0]),.019),(*(p+.203*side-[0,end*.78,.031]),.009),(*(p+.227*side-[0,end,.06]),0)],6,2,'hair')
        if role=='ChainedPaleGhoul':
            loft('f'+l+'_lower',(123,89,79),[(s*.79,1.61,.132,0),(s*.859,1.445,.232,.112),(s*.942,1.204,.391,.123),(s*.972,.883,.523,.077),(s*.987,.69,.575,0)],22,4)
        if role=='SpinebackCorpseCrawler':
            loft(C,(88,68,64),[(s*.114,1.66,.181,0),(s*.258,1.559,.335,.086),(s*.419,1.327,.443,.061),(s*.346,1.188,.615,.052),(s*.281,1.104,.721,.067),(s*.248,1.077,.757,0)],17,3)
            for i in range(4):
                x=s*(.211+i*.039)
                loft(C,(149,122,102),[(s*.282,1.14,.691,0),(x,1.075,.736,.019),(x*1.131,1.004,.81,.017),(x*1.12,.976,.859,.013),(x*.981,1.021,.903,0)],9,3,'bone')
        if role=='RuinSkulker':
            loft([P,'spine',C,K],(71,52,47),[(s*.138,.938,.032,0),(s*.142,1.238,-.064,.183),(s*.133,1.668,-.061,.19),(s*.117,1.961,.103,.172),(s*.071,2.062,.375,.11),(s*.05,2.011,.48,0)],21,4)
        if role=='VeiledRuinWraith':
            loft([H,H,J],(133,122,118),[(s*.096,2.437,.433,0),(s*.122,2.363,.487,.043,.088),(s*.101,2.292,.518,.031,.066),(s*.081,2.195,.532,.034,.072),(s*.029,2.151,.583,.041),(0,2.157,.585,0)],22,4)
        if role=='ForestSorcerer':
            for i in range(6):
                panel(P,'steel',(85,63,87),lambda u,v:(s*u*(.132+.013*i),1.286-.152*i-.21*v-.083*(1-u),.462+.029*i-.06*u*u+.016*v))
        if role=='CorruptedKnight':
            for i in range(5):
                panel(C,'steel',(89+i*4,78+i*4,87+i*4),lambda u,v:(s*u*(.39-.024*i),2.176-.141*i-.19*v-.085*(1-u)**2+.006*sin(39*u+6*i),.547-.027*i-.217*u*u+.057*v+.006*sin(17*u)))
        if role=='MarchingAxeman':
            for i in range(4):
                panel(a,'steel',(84,83,88),lambda u,v:(s*(.296+.119*i+.197*v),2.098-.061*i+(.361+.042*v)*cos(3.52*u-1.69),.019+.391*sin(3.52*u-1.69)))
        if role=='LanternWarden':
            for i in range(5):
                panel(P,'steel',(79,77,88),lambda u,v:(s*(.205+(.269+.034*i+.031*v)*sin(u*2.24)),1.298-.133*i-.193*v+.047*u,(.432+.039*i+.025*v)*cos(u*2.24)))
    if role=='HoodedScytheRevenant':
        def hood(u,v):
            t=4.71*(u-.5)
            rad=.267+.035*v+.018*cos(19*t+v*3)
            return (rad*sin(t)*(1+.441*v*max(0,-cos(t))),2.093+rad*cos(t)-.192*v**2,.991-.68*v+.014*sin(31*t))
        panel(H,'hair',(71,65,59),hood,81,28)
    # Accumulate visibility from a Fibonacci sphere on a local depth grid.
    chunks=list(sections())
    for m,b,d,f in chunks:
        d[0]*=scale;d[1]/=scale
        d[1]/=np.maximum(np.linalg.norm(d[1],axis=1,keepdims=True),1e-12)
    p=np.concatenate([d[0] for m,b,d,f in chunks])
    n=np.concatenate([d[1] for m,b,d,f in chunks])
    lit=np.zeros(len(p));tot=lit.copy()
    for i in range(16):
        y=(i+.5)/8-1;theta=i*2.39996
        ray=A([cos(theta)*(1-y*y)**.5,y,sin(theta)*(1-y*y)**.5])
        u=A([-sin(theta),0,cos(theta)])
        ij=np.floor((p@A([u,np.cross(ray,u)]).T)*48).astype(int)
        ij-=ij.min(0);key=ij[:,0]+ij[:,1]*(ij[:,0].max()+1)
        depth=p@ray;buf=np.full(key.max()+1,-np.inf)
        np.maximum.at(buf,key,depth)
        w=np.maximum(0,n@ray)
        tot+=w;lit+=w*np.clip((buf[key]-depth-.013)*17,0,1)
    shade=1-.61*lit/np.maximum(tot,.01)
    start=0
    for m,b,d,f in chunks:
        end=start+len(d[0])
        if m!='glow':d[3]*=shade[start:end,None]
        start=end

if __name__=='__main__':
    # Reuse the complete IV assembly in memory. Keep the IV joint identifiers for compatibility.
    src=Path(__file__).with_name('build_iv.py').read_text(encoding='utf-8-sig')
    mark="model='SK_'+role+'HauntIV'"
    assert src.count(mark)==1
    src=src.replace(mark,"fifth(role,kin,parts,bones,loft,stripe,spur,r,A(scale))\n"+mark).replace('HauntIV','HauntV')
    src=src.replace('field+=noise(N,N)*.13','field+=noise(N,N)*.11-.26*np.exp(-abs(noise(21,25)+noise(88,87)*.13)*24)+noise(247,13)*.11')
    exec(compile(src,'build_iv.py','exec'))

