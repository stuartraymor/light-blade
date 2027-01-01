"""Final garment fitting. Accepts a mutable glTF document and bytearray from Cast.
finish(g, buf, stem) mutates only existing clothed vertex channels and dyes.
Calling this script directly runs an in-memory audit and writes no GLBs.
"""
import numpy as np
from numpy import sin,cos,pi,exp,clip

def helmet(p,kind):
    x,y,z=p.T
    a=np.arctan2(z-.025,x)
    w=np.hypot(x,z-.025)
    r=.186 if kind=='Farmer' else .13
    if len(p)==540:
        # Move the stacked rim onto the actual felt brim and take out the wavy gap.
        y-=.021*sin(2*a)
        y[:]=1.759+(y-1.747)*.49
        x*=.985
        z[:]=.025+(z-.025)*.985
    elif len(p)==432:
        x*=1.062
        z[:]=.028+(z-.028)*1.051
        y+=.004
    elif len(p)==325:
        # Stop the squared crown breaking the hatband and pinch the front.
        t=clip((y-1.763)/.08,0,1)
        edge=(abs(x/.113)**2+abs((z-.028)/.127)**2)**.5
        s=1/np.maximum(1,edge)
        x*=s*(1-.11*t**2)
        z[:]=.028+(z-.028)*s-.009*t
        y-=.012*t*t*exp(-((x-.034)/.036)**2)
    out=clip((w/r-.53)*2.2,0,1)
    y+=out*(.011*sin(2*a)+.005*cos(5*a)+.014*cos(a))
    if kind=='Stablehand':
        y+=.36*clip(y-1.791,0,.12)-.015
        x*=.978

def hood(u,t):
    a=(u-.5)*4.4
    # Rebuild the sagittal crown around the skull. Radius stays positive through the rim.
    s=sin(t*pi*.5)
    q=cos(t*pi*.5).clip(.00002,1)**.63
    r=.152*q+.117*(1-t)**3
    r+=q*(.007*sin(6*a+13*t)+.012*sin(2.8*a+25*t)*exp(-((t-.23)/.23)**2))
    x=r*sin(a)+.009*t**3
    y=1.446+.388*s+(.04*cos(a)+.009*cos(7*a+3*t))*(1-t)
    z=.023+.07*s+.091*s**4-r*cos(a)+.014*sin(3*a+4*t)*(1-t)
    return np.column_stack([x,y,z])

def hood_fit(p,slot,uv,lo):
    count=len(p)
    if slot=='pine' and count==4929:
        p[:]=hood(uv[:,0]/2,uv[:,1]/1.3)
    elif slot=='pine' and count==441:
        rows=p.reshape(49,9,3)
        rows[:]=rows-rows[:,:8].mean(1)[:,None]+hood(float(rows[:,0,0].mean()>0),np.arange(49)/48)[:,None]
    elif slot=='thread' and count==10 and lo<460:
        rows=p.reshape(2,5,3)
        t=((lo//10)%23*2+1+np.arange(2))/48
        rows[:]=rows-rows[:,:4].mean(1)[:,None]+hood(float(rows[:,0,0].mean()>0),t)[:,None]+[0,0,.008]
    elif slot=='pine' and count==495:
        # Flatten the old circular rope collar into overlapping gathered fabric.
        q=p.reshape(55,9,3)
        center=q[:,:8].mean(1)
        rel=q-center[:,None]
        a=np.arctan2(center[:,0],center[:,2]-.02)
        y=center[:,1]-.038+.016*sin(4*a+lo*.031)-.034*cos(a)
        center[:,1]=y
        center[:,2]=.02+(center[:,2]-.02)*.96
        q[:]=center[:,None]+rel*[.65,.83,.6]
    elif slot=='pine' and count==15375:
        # Gravity gathers at the pack. Preserve selvages so the seam binding follows.
        u=uv[:,0]/2
        v=uv[:,1]/3.6
        q=2*u-1
        fan=q+.068*sin(5*v+3*q)+.04*sin(11*q+3*v)
        folds=.037*sin(12*fan+3*v)+.011*sin(26*fan+4*v)+.0038*cos(49*fan+8*v)
        w=abs(sin(pi*u))**.52*abs(sin(pi*clip(v,0,1)))**.68
        drift=.02*sin(8*v+4*q)+.013*sin(7*q-4*v)
        p[:,0]+=drift*w
        p[:,1]+=(.036*sin(5*q+2*v)+.011*sin(16*q+4*v))*w
        p[:,2]+=(folds-.038)*w

def blocks(tri):
    mx=np.maximum.accumulate(tri.max(1))
    mn=np.minimum.accumulate(tri.min(1)[::-1])[::-1]
    split=np.flatnonzero(mx[:-1]<mn[1:])+1
    return zip(np.r_[mn[0],mn[split]],np.r_[mx[split-1],mx[-1]]+1)

def finish(g,buf,role):
    role=role.replace('MasterTailored','').replace('TrailTailored','')
    hero=role=='Kaelen'
    female=role in ('Innkeeper','Healer','Merchant','Hunter','Elder')
    apron=role in ('Smith','Stablehand','Innkeeper','Healer')
    eye=1.516 if female else 1.659
    belt=.957 if female else 1.052
    # shoulder extension, shoulder skew, overskirt length, asymmetry, wrap
    drop,bias,hem,split,angle={
        'Smith':(0,0,.104,.07,0),'Farmer':(0,0,-.055,.048,.26),
        'Stablehand':(0,0,-.049,-.071,0),'Healer':(0,0,.139,-.035,0),
        'Innkeeper':(0,0,-.032,.075,0),'Merchant':(-.096,.011,.031,.017,-.055),
        'Elder':(.072,-.096,.101,-.059,.16),'Wayfarer':(.064,-.054,.085,.063,-.197),
        'Hunter':(-.091,.132,-.073,-.062,.07),'Guard':(-.074,-.114,.049,-.013,0),
        'Kaelen':(-.033,.044,-.02,.035,.185)
    }[role]
    def access(idx):
        a=g['accessors'][idx]
        b=g['bufferViews'][a['bufferView']]
        return np.frombuffer(buf,dtype={5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']],count=a['count']*dict(VEC2=2,VEC3=3,VEC4=4,SCALAR=1)[a['type']],offset=b['byteOffset']).reshape(a['count'],-1)
    for item in g['meshes'][0]['primitives']:
        mat=g['materials'][item['material']]
        slot=mat['name']
        trim=slot.endswith('_Border')
        if not trim and slot not in ('pine','boots','belt','thread','latten','jerkin','shirt','trousers','skirt','bracers','pack'):continue
        attr=item['attributes']
        v,n,uv,c,j=[access(attr[k]) for k in ['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0']]
        tri=access(item['indices']).reshape(-1,3)
        old=v.copy()
        for lo,hi in blocks(tri):
            p=v[lo:hi]
            m=len(p)
            pt=p.mean(axis=0)
            x,y,z=p.T
            joint=j[lo,0]
            if joint==44:
                if hero:hood_fit(p,slot,uv[lo:hi],lo)
                elif role in ('Farmer','Stablehand') and slot in ('thread','jerkin') and m in (540,432,323,325):helmet(p,role)
                continue
            if hero and slot=='pine':hood_fit(p,slot,uv[lo:hi],lo)
            if not hero and slot=='latten' and m==323 and abs(pt[0]-.041)<.002 and pt[2]>.2:
                # Old pin now sits beneath the new collar.
                z-=.105
            if slot=='jerkin' and joint==4 and m==36 and pt[2]>.06:
                z-=.057*clip((y-belt)/.11,0,1)
            if apron and abs(pt[0])<.101 and pt[2]>.196 and belt-.188<pt[1]<belt-.09 and m in (75,323):
                # Reshape the three identical pouches by trade.
                k=int(round(pt[0]/.077))
                if role=='Innkeeper' or (role=='Stablehand' and k>0):
                    z-=.174
                elif role=='Healer':
                    x[:]=pt[0]+(x-pt[0])*.78+.016
                    y[:]=belt+(y-belt)*(.89+.12*k)
                    z+=.013
                elif role=='Smith':
                    y+=.016*k
                    z+=.012
            if role in ('Hunter','Guard','Wayfarer') and slot=='latten' and abs(pt[0]-.023)<.009 and pt[1]>belt+.21 and pt[2]>.21:
                z-=.062
            # Series of gathered lower layers. Move the edge cords and stitches too.
            lower=(trim and m in (1692,2790)) or (slot=='boots' and m in (432,512) and joint==1 and pt[1]<belt) or (slot=='thread' and m==10 and pt[1]<belt-.041 and pt[2]>.095)
            if apron and slot=='belt' and m==376:lower=True
            if not apron and slot=='latten' and m==77 and joint==1 and pt[2]>.155 and pt[1]<belt:lower=True
            if lower:
                u=clip((belt-y)/(.42 if not female else .63),0,1)
                w=u*u*(3-2*u)
                across=clip(x/.22,-1,1)
                y-=w*(hem+split*across+.023*sin(x*26+z*9))
                if not apron:
                    radius=angle*w
                    x[:],z[:]=x*cos(radius)-z*sin(radius),z*cos(radius)+x*sin(radius)
                    if role=='Guard':
                        x*=.84
                        z+=.048*w
                    if role=='Merchant':x-=np.sign(pt[0])*.029*w
                z+=u*(.018+.012*sin(43*x+7*y)+.006*sin(44*y-11*x))
                if role=='Stablehand':x+=.055*w
                if role=='Innkeeper':x*=1+.15*u
            if trim and m==3240 or joint==4 and ((slot=='shirt' and m==18 and role in ('Hunter','Elder')) or (slot=='boots' and m==976) or (slot=='thread' and m==10 and pt[1]>belt+.11 and (not hero or lo>=4667)) or (slot=='latten' and m in (325,288,77) and pt[1]>belt+.148 and pt[2]>.175 and not apron)):
                a=np.arctan2(x,z-.024)
                t=clip((eye-.107-y)/.195,0,1)
                f=.008*sin(a*7+5*t)+.006*sin(a*11+t*8)
                y-=t*(drop+bias*sin(a)+f)-.009*cos(a*5+t)
                if role in ('Guard','Hunter','Wayfarer','Merchant'):
                    x*=1+.07*t
                    z+=.042*t*cos(a)
                if hero:
                    y-=.042*(1-t)+.015*cos(a)
                    z-=.017*cos(a)
                x+=sin(a)*f
                z+=cos(a)*f
        X,Y,Z=old.T
        if slot=='skirt':
            slope=clip((belt-Y)/(.69 if female else .38),0,1)
            a=np.arctan2(X,Z-.02)
            f=(.006+.009*slope)*sin(a*12+4*Y+sin(12*Y))
            v[:,0]+=f*sin(a)
            v[:,2]+=f*cos(a)
            if role in ('Guard','Farmer','Wayfarer','Kaelen'):
                v[:,0]*=1-.13*slope
                v[:,2]*=1-.07*slope
            if role in ('Guard','Farmer'):v[:,1]+=.082*slope
            if role=='Hunter':v[:,1]+=.14*slope**2
            if role=='Stablehand':v[:,1]+=.11*slope
        if slot in ('shirt','boots','skirt','pine','jerkin','trousers') or trim:
            wave=sin(X*82+31*Y+Z*22)+.49*sin(19*X-38*Y+sin(66*Z))
            grime=clip(1.08-Y,0,1)
            c[:,:3]*=(.94+.044*wave-.24*grime**2)[:,None]
            sleeve=(np.abs(X)>.226)&(Y>belt+.04)&(Y<eye-.15)&(j[:,0]!=44)
            if slot=='shirt':
                v+=n*((.009+.006*sin(104*Y-13*X+35*Z)+.003*sin(224*Y+78*X))*sleeve)[:,None]
            if slot=='pine':
                mat['pbrMetallicRoughness']['baseColorFactor']=[.053,.095,.037,1]
        if not np.array_equal(v,old):
            tri_pts=v[tri]
            a,b,h=tri_pts.transpose(1,0,2)
            normal=np.cross(b-a,h-a)
            nn=np.zeros_like(n)
            for k in range(3):np.add.at(nn,tri[:,k],normal)
            nn/=np.maximum(1e-12,np.linalg.norm(nn,axis=1)[:,None])
            nn[(nn*n).sum(1)<0]*=-1
            changed=np.any(v!=old,axis=1)
            n[changed]=.14*n[changed]+.86*nn[changed]
            n/=np.maximum(1e-12,np.linalg.norm(n,axis=1)[:,None])
            g['accessors'][attr['POSITION']].update(min=v.min(0).tolist(),max=v.max(0).tolist())
        assert np.isfinite(v).all() and np.allclose(np.linalg.norm(n,axis=1),1,atol=.0001)
        np.clip(c,0,1,out=c)


if __name__=='__main__':
    import json,struct
    from pathlib import Path
    for path in sorted((Path(__file__).resolve().parent.parent/'Cast').glob('*Tailored.glb')):
        with path.open('rb') as f:
            f.seek(12)
            n,tag=struct.unpack('<I4s',f.read(8))
            assert tag==b'JSON'
            g=json.loads(f.read(n))
            f.read(8)
            buf=bytearray(f.read())
        count=0
        def untouched():
            for p in g['meshes'][0]['primitives']:
                for t in p['targets']:yield t['POSITION']
                if g['materials'][p['material']]['name'] in ('skin','eyes','brows'):
                    yield from p['attributes'].values()
            yield g['skins'][0]['inverseBindMatrices']
            for clip in g['animations']:
                for s in clip['samplers']:yield s['output']
        def fingerprints():
            result=[]
            for idx in sorted(set(untouched())):
                v=g['bufferViews'][g['accessors'][idx]['bufferView']]
                start=v['byteOffset']
                result.append(hash(bytes(buf[start:start+v['byteLength']])))
            return result
        before=fingerprints()
        finish(g,buf,path.stem)
        assert before==fingerprints()
        print(path.stem,len(before),'accessors unchanged',flush=True)
        del buf


