"""HauntVI. Use python -B build_vi.py [optional roster key(s)] beside the previous generators."""
import math
from pathlib import Path
import sys
import numpy as np
from sculpt import roster
A=np.array
def sixth(role,kin,parts,bones,loft,stripe,spur,r,scale):
    names=list(bones)
    # Cranial widths, vault heights, muzzle projection, lower-jaw closure and upper body span.
    profile={
        'ForestSorcerer':(.88,.86,.86,.014,.924),
        'LanternImp':(.78,.75,.94,.078,.88),
        'RuinSkulker':(.81,.73,1.06,.094,.91),
        'AntleredForestHorror':(.794,.73,.84,.103,.94),
        'AntleredLord':(.89,.792,.87,.097,1.065),
        'AntleredHorror':(.765,.701,.82,.123,.87),
        'MossboundElkHorror':(.838,.75,.82,.111,1.044),
        'SpinebackCorpseCrawler':(.855,.762,.858,.103,.921),
        'ChainedPaleGhoul':(.89,.831,.89,.07,1.011),
        'GraveyardRevenant':(.813,.784,.891,.082,.843),
        'HoodedScytheRevenant':(.837,.799,.867,.082,.908),
        'CorruptedKnight':(.893,.928,.811,.0,.912),
        'LanternWarden':(.819,.869,.794,.0,.893),
        'MarchingAxeman':(.912,.851,.84,.0,.965),
        'VeiledRuinWraith':(.814,.877,.939,.085,.827),
        'WingedGargoyle':(.867,.842,.892,.065,.947),
        'VesperFlight':(.79,.816,.906,.071,.843)
    }
    sx,sy,sz,close,span=profile[role]
    H='head';J='jaw';C='chest'
    head=bones[H][1]/scale
    rng=np.random.default_rng(27731+sum((i+1)*ord(x) for i,x in enumerate(role)))
    hart=kin=='Hart';plate=kin=='Blackthorn';bat=kin=='Vesper';wizard=role=='ForestSorcerer'
    mortal=kin=='Griever' and role not in ('RuinSkulker','LanternImp')
    # Work in the common pre-scaled bind space. Add details before transferring to the revised proportions.
    for items in parts.values():
        for d,f in items:
            d[0]/=scale; d[1]*=scale
    for s in (-1,1):
        if plate:
            bronze=(157,111,79) if role=='LanternWarden' else (121,119,115)
            # Recessed nasal vents and forged visor ridge.
            for j in range(6):
                x=s*(.023+.014*j)
                z=.946-.061*(j/5)**2
                stripe(H,(14,14,19),(x,2.107+.014*j,z),(x*1.16,2.19+.008*j,z-.073),.005,.68,'wet',9)
                stripe(H,bronze,(x+.005*s,2.106+.014*j,z),(x*1.16+.005*s,2.189+.008*j,z-.073),.0028,.73,'steel',7)
            for j in range(9):
                q=j/8
                x=s*(.028+.136*q)
                y=2.355+.072*q
                z=.815-.149*q*q
                stripe(H,bronze,(x,y,z-.021),(x,y,z+.013),.012,.92,'steel',10)
        elif mortal or hart:
            # Temporal fascia around the exposed malar arch.
            for j in range(9):
                h=j/8
                def q(x,y,z,w):return (*(head+[s*x,y,z]),w)
                c=(123,99,80) if hart else (124,81,70)
                loft(H,c,[q(.092,.089+h*.04,.116,0),q(.153,.05+.026*h,.088+.052*h,.004),q(.164,.024-.019*h,.102+.035*h,.006),q(.134,-.052-.072*h,.153,.003),q(.119,-.075-.091*h,.146,0)],6,3)
        elif bat or kin=='Griever':
            for j in range(4):
                spur(H,head+[s*(.079+.019*j),.11,.12-.04*j],[s*(.041+.041*j),.158-.024*j,-.259-.034*j],.035,(87+7*j,69,59),11)
    def deform(p,b):
        v=p.copy()
        x,y,z=v.T
        if b in (H,J):
            u=np.clip((y-head[1]-.13)*4,0,1)
            x*=sx+(.29*u if hart else 0)
            y[:]=head[1]+(y-head[1])*(sy+(.192*u if hart else 0))
            z[:]=head[2]+(z-head[2])*sz
            if b==J:
                y+=close*np.clip((z-head[2]+.011)*4,0,1)
            if hart:
                y+=.093*np.clip((z-.76)*3,0,1)
            if plate:
                z-=.046*np.clip((z-.73)*5,0,1)
        elif b.startswith('wing_'):
            x+=np.sign(x)*np.maximum(abs(x)-.46,0)*(.33 if bat else .06)
            y+=np.maximum(abs(x)-.81,0)*.138
        elif b.startswith(('fl_','fr_','digit_')):
            x*=span
            if mortal:
                x+=np.sign(x)*np.clip((1.12-y)*.23,0,.182)
        elif b in ('chest','spine','neck','hips'):
            x*=1+(span-1)*np.clip(y-.65,0,1)
            if b in ('spine','hips'):
                x*=1-.109*np.exp(-((y-1.28)/.26)**2)
        return v
    coat=[]
    for m,items in list(parts.items()):
        for d,f in items:
            b=names[d[4][0,0]]
            v,n,uv,col,joints,weights=d
            v[:]=deform(v,b)
            x,y,z=v.T
            n/=np.maximum(1.e-8,np.linalg.norm(n,axis=1,keepdims=True))
            if m in ('bone','hide','steel','hair'):
                # World-space chromatic mottling suppresses repeated UV swatches.
                a=np.sin(21*x+np.cos(26*y)+z*12)+.61*np.cos(43*y+19*z+np.sin(53*x))
                dust=np.sin(96*z+65*x+3*np.sin(34*y))*np.cos(57*y-64*x)
                col*=np.clip(.99+.105*a+.115*dust,.62,1.35)[:,None]
                if m=='steel':
                    col*=[1.031,1.007,.79]
                    col+=np.clip((dust-.74)*.16,0,.05)[:,None]*[1,.59,.31]
                if m=='bone':
                    col*=[.898,.853,.809]
                if m=='hide' and b in (H,J):
                    v+=n*(.00186*dust+.0011*a)[:,None]
                    veins=np.exp(-18*np.abs(np.sin(y*29+x*15)+.58*np.sin(z*69+3*y)))
                    col*=1-veins[:,None]*[.101,.28,.274]
                if m=='hair' and kin=='Shroud':
                    k=np.clip((1.81-y)*1.37,0,1)
                    v[:,2]+=k*(.041*np.cos(29*x+3*y)+.007*np.sin(87*x-4*y))
                if m=='hair' and (hart or bat or b in (H,'neck') or kin=='Shroud'):
                    coat.append(d)
            if m=='glow':
                col*=[.73,.52,.36] if not hart else [.45,.66,.71]
    if coat:
        v,n,uv,col,ji,w=[np.concatenate(x) for x in zip(*coat)]
        # Short guard hairs follow existing skinned surfaces and inherit root joint weights.
        count=3450 if hart else 1960 if kin=='Shroud' else 1200
        idx=rng.integers(len(v),size=count)
        p=v[idx];nor=n[idx]
        scaleL=.109 if hart else .077 if bat else .051 if not wizard else .038
        length=scaleL*rng.uniform(.46,1.68,(count,1))
        dirn=nor*.61+[0,-.89,-.24]+rng.normal(0,.115,p.shape)
        u=np.cross(dirn,[0.,0.,1.])
        u/=np.maximum(np.linalg.norm(u,axis=1,keepdims=True),1.e-7)
        width=u*rng.uniform(.00096,.0031,(count,1))
        t=np.array([0,.42,.76,1])[None,:,None]
        q=p[:,None,:]+length[:,None,:]*(t*dirn[:,None,:]+t**2*[0,-.264,.116])
        q-=.0032*nor[:,None,:]
        delta=width[:,None,:]*(1.01-t)
        pos=np.stack([q+delta,q-delta],axis=2).reshape(-1,3)
        uvh=np.tile([[0,0],[.071,0],[0,.29],[.071,.29],[0,.56],[.071,.56],[0,.83],[.071,.83]],(count,1))
        clr=col[idx]*rng.uniform(.63,1.71,(count,1))
        ids=(np.arange(count)[:,None]*8+[0,2,4]).reshape(-1,1)
        faces=(ids+[0,1,3,3,2,0]).reshape(-1,3)
        rep=lambda a:np.repeat(a,8,axis=0)
        for face,direction in [(faces,1),(faces[:,::-1],-1)]:
            parts['hair'].append(([pos.copy(),direction*rep(nor),uvh.copy(),rep(clr),rep(ji[idx]),rep(w[idx])],face))
    for items in parts.values():
        for d,f in items:
            d[0]*=scale;d[1]/=scale
            d[1]/=np.maximum(1.e-9,np.linalg.norm(d[1],axis=1,keepdims=True))
            d[3]=np.clip(d[3],0,1)
    for b,(parent,p) in list(bones.items()):
        bones[b]=(parent,deform((p/scale)[None,:],b)[0]*scale)

def run(role):
    env={'__file__':str(Path(__file__).resolve()),'__name__':'__main__','sixth':sixth}
    src=Path(__file__).with_name('build_v.py').read_text(encoding='utf-8-sig')
    src=src.replace('HauntV','HauntVI').replace('    # Accumulate visibility','    # Accumulate visibility')
    marker="    exec(compile(src,"
    src=src.replace(marker,'''    src=src.replace("model='SK_'+role+'HauntVI'", "sixth(role,kin,parts,bones,loft,stripe,spur,r,A(scale))\\nmodel='SK_'+role+'HauntVI'")
    src=src.replace("np.repeat((222+field*39)[:,:,None],3,2)","(215+field*36)[:,:,None]+noise(22,29)[:,:,None]*[10,3,-7]+noise(153,266)[:,:,None]*[7,4,2]")
    src=src.replace("198+field*52","183+field*46+noise(79,44)*12")
    exec(compile(src,''')
    sys.argv=['build_vi.py',role]
    exec(compile(src,'build_v.py','exec'),env)
if __name__=='__main__':
    for role in (sys.argv[1:] or list(roster)):run(role)
