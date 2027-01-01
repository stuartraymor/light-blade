"""Artisan close-ups. Recut garments and model locks in place of old alpha cards."""
import wardrobe as w
from wardrobe import np,sp,sin,cos,pi,tau,soft,tube,buckle,A,rng,patch
from math import exp
from verify_wardrobe import parse
from pathlib import Path

head='head'
hip='pelvis'
save=w.save
w.out=Path(__file__).resolve().parent/'Artisans'
w.out.mkdir(exist_ok=True)
def braid(x,y,z,length):
    for k in range(3):
        ts=np.linspace(0,1,42)
        tube('brows',head,[(x+.014*cos(t*27+k*tau/3),y-length*t,z+.011*sin(t*27+k*tau/3)) for t in ts],[.016*(1-.58*t) for t in ts],6,d=.63+.15*k)
    tube('thread',head,[(x,y-length+.012,z),(x,y-length-.003,z)],.022)

def face():
    skin=w.groups['skin'][0]
    p,n,u,c,*_=skin
    x,y,z=p.T
    h=y-eye
    width,bridge,jaw,lip,age,asym=[
        (.99,.009,.11,.002,.53,.004),(.9,.013,.04,-.006,.74,-.003),
        (1.,.004,-.08,.003,.19,.001),(1.1,.006,.13,.001,.43,.002),
        (1.,.009,.024,-.002,.35,-.003),(1.03,.003,.13,-.002,.42,.002),
        (.94,.006,-.093,-.001,.16,-.002),(1.18,.011,.06,-.003,.57,-.004),
        (1.12,.004,-.07,.004,.12,.001),(1.,.009,-.09,-.008,.98,.003)][index]
    def zone(cx,cy,rx,ry):
        return np.exp(-((abs(x)-cx)/rx)**2-((h-cy)/ry)**2)*np.clip((z-.065)/.029,0,1)
    nose=zone(0,-.028,.014,.03)
    chin=zone(.032,-.084,.059,.027)
    cheek=zone(.049,-.035,.023,.022)
    brow=zone(.033,.019,.029,.008)
    smile=zone(.024,-.066,.012,.014)
    x+=asym*nose+x*(jaw*chin+(width-1)*nose)
    z+=bridge*nose+.005*cheek+.003*brow-.003*smile
    y+=lip*smile-.008*age*cheek-.006*age*chin
    # Painted lower-lid, temple and nasolabial shading with fine forehead creases.
    wrinkles=np.sin(h*870+20*np.abs(x))**8*zone(.019,.04,.049,.015)
    c[:,:3]*=(1-age*(.19*smile+.22*zone(.03,-.013,.021,.007)+.21*wrinkles))[:,None]
    c[:,1:3]*=(1-.125*cheek-.08*nose)[:,None]
    crown=.122 if female else .127
    def scalp(a,v):
        threshold=.034-.104*(1-cos(a))-.007*sin(4*a+index)
        threshold=max(-.114,threshold)
        q=np.arcsin(threshold/crown)
        theta=q+(pi/2-q)*v
        return A([.098*sin(a)*cos(theta),eye+crown*sin(theta),.028+.122*cos(a)*cos(theta)])
    patch('brows',head,lambda u,v:(*scalp(u*tau,v),.59),44,14)
    for i in range(112):
        a=i*tau/112
        shift=.31*sin(index+1)+.08*sin(a*5)
        d=rng.uniform(.47,1.)
        lock=[]
        for v in np.linspace(1,0,9):
            t=a+shift*v
            p=scalp(t,v)+[.008*sin(t)*(1-v),.004,.008*cos(t)*(1-v)]
            lock.append(p)
        fall=.019+.022*(1-cos(a))
        if index in (2,4,6) and cos(a)<.6:fall+=.062
        lock.append(lock[-1]+[.008*sin(a),-fall*rng.uniform(.63,1),-.016])
        tube('brows',head,lock,[.003,.005,.008,.009,.011,.011,.01,.009,.008,.0003],5,d=d)
    if index in (2,4,6,9):
        braid(.089,eye-.014,.067,.224 if index!=9 else .157)
    if index in (0,1,3,7):
        points=w.groups['skin'][0][0]
        normals=w.groups['skin'][0][1]
        for anchor,direction in zip(points,normals):
            x0,y0,z0=anchor
            dy=y0-eye
            if not(-.119<dy<-.044 and z0>.068 and direction[1]<.45):continue
            if abs(x0)<.027 and -.079<dy<-.058:continue
            if abs(x0)<.022 and dy>-.052:continue
            if abs(x0)>.032 and dy>-.081+abs(x0)*.47:continue
            length={0:.068,1:.032,3:.012,7:.046}[index]*rng.uniform(.48,1.)
            if dy>-.061:length=.008
            tube('brows',head,[anchor-.002*direction,anchor+.005*direction-[0,.005,0],anchor+.009*direction-[x0*.24,length,0]],[.003,.0032,.0002],4,d=rng.uniform(.45,1))
    for sign in [-1,1]:
        if index in (2,5,6):
            tube('latten',head,[(sign*.082,eye-.058+.016*sin(a),.034+.014*cos(a)) for a in np.linspace(0,tau,18)],.0022,5)
        if index==9:
            tube('latten',head,[(sign*.031+.024*sin(a),eye+.021*cos(a),.153) for a in np.linspace(0,tau,32)],.0016,6)
            tube('latten',head,[(0,eye+.004,.157),(sign*.008,eye+.004,.153)],.0015)

def dress():
    # Keep the human base, replace the former collar, apron, belts, grouped bottles and hair cards.
    for name in list(w.groups):
        if name in ('latten','pack','thread','belt') or (name=='plate' and index!=3):
            del w.groups[name]
        else:w.groups[name]=w.groups[name][:1]
    face()
    if female:
        p=w.groups['skirt'][0][0]
        x,y,z=p.T
        a=np.arctan2(x,z-.018)
        t=np.clip((waist-y)/.8,0,1)
        r=(.004+.014*t)*(np.sin(14*a+t*3)+.36*np.cos(31*a-t))+.023*t+.011
        x+=r*np.sin(a)
        z+=r*np.cos(a)
        y+=.014*t**7*np.sin(7*a)
    else:
        p=w.groups['skirt'][0][0]
        p[:,2]*=1.14
        p[:,0]*=1.04
    for layer in range(2):
        def girdle(u,v):
            a=tau*u
            y=waist+.014-.047*layer-.049*v+.019*sin(a+.4*index)
            return ((.195*size+.008*layer)*sin(a),y,.024+(.169*size+.004*layer)*cos(a),.86-.15*v)
        patch('belt' if layer==0 else 'jerkin',hip,girdle,58,4,rev=True)
        tube('boots',hip,[girdle(t,1)[:3] for t in np.linspace(0,1,59)],.0045)
    buckle(0,waist-.012+.019*sin(index*.4),.032+.169*size,hip,.032)
    # Quilted travelling collar and three-part clasp.
    neck=eye-.155
    if index in (2,3,4,7,9):
        def tippet(u,v):
            t=u*tau
            scale=.097+.145*v
            return (scale*sin(t),neck+.043-.139*v-.058*v*cos(t)**2+.018*sin(3*t+v*7),.023+(.104+.084*v)*cos(t),.79+.12*sin(7*t+13*v))
        patch('shirt',sp,tippet,86,27,rev=True)
        tube('thread',sp,[tippet(u,.98)[:3] for u in np.linspace(0,1,89)],.004)
        soft('latten',sp,(.041,neck-.124,.212),(.022,.024,.006),1)
    else:
        for i in range(3):
            tube('shirt',sp,[(.118*cos(a),neck-.003-.025*i+.015*cos(3*a+i),.024+.12*sin(a)) for a in np.linspace(0,tau,45)],.022,d=.92-.14*i)
    # Garment panel lifted above belt and bound on the three exposed edges.
    if index in (0,5,6,8):
        mat='bracers' if index==0 else 'thread'
        def apron(u,v):
            q=2*u-1
            return ((.089+.115*v)*q,waist+.28-.753*v+.027*v*q*q,
                    .204*size-.037*q*q+.021*sin(6*v)**2+.007*cos(q*15+2*v)+.029*v,.86+.08*cos(15*q+2*v)-.21*v**5)
        patch(mat,lambda u,v:(sp,hip,min(1,v*2.8)),apron,46,29,rev=True)
        tube('jerkin',hip,[apron(t,1)[:3] for t in np.linspace(0,1,47)],.006)
        for sign in [-1,1]:
            tube('belt',sp,[apron((sign+1)/2,0)[:3],(.107*sign,waist+.342,.157),(.127*sign,neck+.015,.022),(.112*sign,neck-.043,-.099),(.074*sign,waist,-.129)],.009,width=1.63)
            soft('latten',sp,apron(.069 if sign==-1 else .931,.03)[:3],(.007,.007,.007),1)
        for i in range(3):
            x=(i-1)*.077
            soft('jerkin',hip,(x,waist-.153,.243*size),(.038,.062,.019),.41)
            soft('belt',hip,(x,waist-.112,.255*size),(.04,.023,.011),.46)
            soft('latten',hip,(x,waist-.121,.268*size),(.005,.005,.004),1)
    else:
        for i in range(5):
            y=waist+.064+i*.039
            tube('thread',sp,[(-.054,y,.19),(.054,y+.039,.19)],.003,6)
            tube('thread',sp,[(.054,y,.19),(-.054,y+.039,.19)],.003,6)
            for sign in [-1,1]:
                soft('latten',sp,(sign*.054,y,.188),(.005,.005,.006),1)


def trade():
    # Soft leather cross-body cases, fittings and occupation kit.
    side=-1 if index in (1,3,4,5,7) else 1
    x=side*.198
    soft('jerkin',hip,(x,waist-.082,.109),(.064,.089,.052),.41)
    soft('pack',hip,(x,waist-.049,.149),(.067,.048,.024),.39)
    buckle(x,waist-.085,.178,hip,.019)
    if index in (0,8):
        # Carried cross-peen hammer, or an open horseshoe.
        if index==0:
            tube('pack',hip,[(-.203,waist+.029,.092),(-.302,waist-.304,.087)],.018,12)
            soft('plate',hip,(-.21,waist-.012,.091),(.089,.038,.046),.42)
            for s in (-1,1):soft('plate',hip,(-.21+s*.078,waist-.012,.091),(.02,.045,.046),.5)
        else:
            tube('plate',hip,[(-.19+.062*sin(a),waist-.112-.082*cos(a),.15) for a in np.linspace(-2.54,2.54,28)],.013,9)
            tube('jerkin',hip,[(-.149,waist+.018,.119),(-.149,waist-.046,.163),(-.14,waist+.002,.18)],.008)
    if index in (1,8):
        brim=.186 if index==1 else .13
        for k in range(6):
            tube('thread',head,[(brim*cos(a),eye+.073+.006*k+.021*sin(2*a),.025+brim*sin(a)) for a in np.linspace(0,tau,60)],.005)
        soft('thread',head,(0,eye+.101,.02),(brim,.012,brim),.96)
        soft('thread',head,(0,eye+.129,.028),(.113,.056,.127),.48)
        tube('jerkin',head,[(.115*cos(a),eye+.121,.028+.13*sin(a)) for a in np.linspace(0,tau,48)],.013)
    if index in (2,5,6):
        for i in range(3):
            x=-side*(.164+i*.044)
            y=waist-.089+.018*cos(i*2)
            soft('plate',hip,(x,y,.159),(.024,.042,.028),.83)
            tube('latten',hip,[(x,y+.028,.159),(x,y+.059,.159)],.012,10)
            soft('pack',hip,(x,y+.062,.159),(.011,.012,.012))
            tube('belt',hip,[(x+.025*cos(a),y,.159+.029*sin(a)) for a in np.linspace(0,tau,20)],.005)
        if index==2:
            for k in range(2):
                tube('latten',sp,[(.111*cos(a),eye-.186+.159*sin(a)-k*.022,.042-.164*sin(a)) for a in np.linspace(-pi,0,31)],.003)
            soft('latten',sp,(0,eye-.36,.214),(.017,.026,.01),1)
    if index in (6,9):
        # Woven coif draped over the ears.
        def hood(u,v):
            a=(u-.5)*4.53
            t=v*pi/2
            r=(.153-.031*v+.009*sin(9*a+6*v))*cos(t)
            return (sin(a)*r,eye-.157+.323*sin(t)+.013*cos(3*a)*(1-v),.021-r*cos(a)+.033*v,.76+.095*sin(14*a+v*4))
        patch('thread' if index==6 else 'shirt',head,hood,52,36,rev=True)
        for s in [0,1]:
            tube('jerkin',head,[hood(s,v)[:3] for v in np.linspace(0,1,28)],.007)
    if index==3:
        soft('plate',head,(0,eye+.085,.026),(.124,.088,.142),.89)
        tube('latten',head,[(.122*cos(a),eye+.037,.026+.136*sin(a)) for a in np.linspace(0,tau,49)],.009)
        for sign in [-1,1]:
            soft('plate',head,(sign*.093,eye-.013,.068),(.019,.067,.068),.67)
            for k in range(3):
                soft('latten',head,(sign*.094,eye-.061+.027*k,.134),(.005,.005,.004),1)
        tube('plate',head,[(0,eye+.079,.156),(0,eye-.039,.183)],.009,width=1.5)
    if index in (3,4,7):
        tube('jerkin',sp,[(.138,eye-.159,.014),(.121,eye-.228,.222),(-.147,waist,.192),(-.181,waist-.025,.03)],.011,width=1.83)
        buckle(.023,eye-.33,.228,s=.024)
        if index==4:
            tube('jerkin',sp,[(-.157,.969,-.133),(.167,eye-.015,-.154)],.069,24)
            for i in range(8):
                x=.113+i*.015
                tube('thread',sp,[(x-.028,eye-.076,-.157),(x+.096,eye+.204,-.157)],.004)
                soft('shirt',sp,(x+.08,eye+.17,-.158),(.008,.046,.014))
        else:
            tube('boots',hip,[(.198,waist,.059),(.29,.417,-.172)],.029,14)
            tube('jerkin',hip,[(.198,waist,.059),(.172,waist+.164,.118)],.016,12)
            tube('latten',hip,[(.184,waist-.019,.131),(.208,waist+.021,-.022)],.009)
            soft('plate',hip,(.171,waist+.165,.121),(.026,.026,.026),.83)

def finish(static=False,animate=None):
    dress()
    trade()
    w.label=role+'Master'
    w.g['nodes'][-1]['name']=w.label
    save(animate=animate)
    d,r=parse(w.out/(w.label+'.glb'))
    other,ref=parse(w.src/'models'/('folk_f.glb' if female else 'folk_m.glb'))
    assert np.array_equal(r(0),ref(0)) and d['nodes'][:53]==other['nodes'][:53]
    assert len(d['animations'])==1

if __name__=='__main__':
    w.save=finish
    for index,(role,sex,_,size,*rest) in enumerate(w.cast):
        female=sex=='f'
        eye=1.516 if female else 1.659
        waist=.957 if female else 1.052
        w.resident(index)
