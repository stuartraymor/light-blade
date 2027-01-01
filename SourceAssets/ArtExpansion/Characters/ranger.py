"""KaelenRanger reuses the original bind and fifteen outfit materials."""
import wardrobe as w
from wardrobe import np,sp,sin,cos,pi,tau,soft,tube,buckle,A,rng
from math import exp
from pathlib import Path
from verify_wardrobe import parse

def cloak(u,v):
    t=2*u-1
    # Straight grain at the pack gradually fans into a sweeping bias at the hem.
    q=t+.032*sin(5*t+4*v)+.02*sin(9*t-4*v)
    folds=.86*sin(20*q+3*v)+.39*sin(47*q-2*v)+.21*sin(86*q+7*v)
    cuts=sum(h*exp(-((u-at)/width)**2) for at,width,h in
             [(.062,.009,.072),(.13,.014,.044),(.325,.009,.036),(.752,.006,.075),(.91,.015,.045)])
    fray=.004*sin(302*u)+.007*sin(105*u)+.006*sin(235*u)
    top=1.50-.072*t*t
    end=.409+.059*t+.065*t*t+.024*sin(14*t)+fray+cuts
    return (t*(.222+.102*v)+.263*v**2.6+.022*v*sin(8*v+3*t),
            top*(1-v)+v*end-.028*v*sin(4*v+3*t)+.004*v*v*folds,
            -.147-.082*v-.161*v*v+.151*t*t*(1-v)**2+(.008+.034*v)*folds-.068*v*t,
            .78-.074*folds-.24*v**9-.072*sin(7*t))
def custom_patch(name,bone,fun,m=24,n=12,reps=(1,1),rev=False):
    if fun.__name__=='cape':
        return original(name,bone,cloak,204,74,reps,rev)
    if fun.__name__=='hood':
        def hood(u,v):
            x,y,z,d=fun(u,v)
            a=(u-.5)*4.4
            ridge=(.014*sin(39*v+2*a)+.009*cos(52*v-3*a))*exp(-((v-.22)/.16)**2)
            return (x+ridge*sin(a)+.014*v**3,y-.024*v**4,
                    z-ridge*cos(a)-.062*v**4-.018*sin(pi*u),d-.085*cos(v*32))
        return original(name,bone,hood,92,52,reps,rev)
    return original(name,bone,fun,m,n,reps,rev)
original=w.patch

def reshape():
    # Move border welts with the cloth, replace the original fringe and hip sheath.
    for name,parts in w.groups.items():
        keep=[]
        for p,n,u,c,j,s,i in parts:
            center=p.mean(axis=0)
            if name=='pine' and len(p)==10:continue
            if name in ('boots','latten') and abs(p[0,0]-.199)<.034 and p[:,2].max()<.1 and .90<p[:,1].max()<1.12:continue
            if name in ('pine','thread') and set(j[:,0])=={44} and len(p)<800:
                v=np.arcsin(np.clip((p[:,1]-1.445)/.344,0,1))*2/pi
                p[:,0]+=.014*v**3
                p[:,1]-=.024*v**4
                p[:,2]-=.062*v**4
            if (center[2]<-.19 and center[1]>1.08 and name not in ('pine','plate')):
                x,y,z=p.T
                # Offset bedroll and cant leather under its weight.
                y+=.048*x+.005*np.sin(35*x)
                x+=.016*(y-1.28)+.012*np.clip((y-1.375)/.05,0,1)
                z+=.007*np.cos(x*31+y*27)
                if name in ('pack','jerkin'):
                    z+=.004*np.sin(83*y-14*x)
            keep.append((p,n,u,c,j,s,i))
        w.groups[name]=keep
    def skirt(u,v):return (sp,'pelvis',min(1,v*2.3))
    for edge in (0,1):
        def piping(s,t):
            k=.006*s if edge==0 else 1-.006*s
            x,y,z,d=cloak(k,t)
            return (x,y,z-.002,.66*d)
        original('pine',skirt,piping,2,74,(.04,3))
    for i in range(272):
        u=i/272
        p=A(cloak(u,1)[:3])
        length=rng.uniform(.004,.026)*(1+.45*sin(54*u))
        tube('pine','pelvis',[p+[0,.007,0],p+[.002,-.005,-.001],p+[.009,-length,-.004]],[.0021,.0016,.0001],4,d=rng.uniform(.46,.91))
    for i in range(89):
        if i in [5,6,9,11,63,64,65,67]:continue
        tube('thread','pelvis',[A(cloak((i+s)/89,.978)[:3])+[0,0,-.002] for s in (.05,.65)],.0011,4,d=.42)

def bind_pack():
    # Tucked flap contours scallop at the corners and bow over a packed gusset.
    def flap(u,v):
        t=u*2-1
        return (.153*t*(1-.088*v*v),1.399-.164*v+.039*t*t*v+.009*t+.004*sin(6*t+4*v),
                -.355+.025*t**6-.015*sin(pi*v)-.006*cos(11*t+v)+.004*sin(23*t+v*6),
                .84-.13*t*t-.16*v**8+.046*sin(24*t+v*9))
    original('pack',sp,flap,60,26,(.92,.54))
    tube('boots',sp,[flap(t,1)[:3] for t in np.linspace(0,1,73)],.004)
    for i in range(44):
        tube('thread',sp,[A(flap((i+s)/44,.946)[:3])+[0,0,-.002] for s in (0,.62)],.0011,4,d=.86)
    soft('jerkin',sp,(.006,1.163,-.349),(.127,.068,.035),.36)
    soft('pack',sp,(.006,1.19,-.375),(.126,.033,.018),.5)
    for sign in (-1,1):
        x=sign*.094
        path=[(x+.006*sin(y*13),y,-z) for y,z in [(1.085,.347),(1.106,.386),(1.18,.397),(1.209,.398),(1.232,.375),(1.25,.366),(1.325,.38),(1.39,.363),(1.425,.315)]]
        tube('boots',sp,path,.005,10,width=3.1)
        for k in [-1,1]:
            tube('jerkin',sp,[A(t)+[k*.014,0,-.003] for t in path],.0019,5)
        buckle(x,1.206,-.405,s=.019)
        tube('jerkin',sp,[(x,1.208,-.407),(x,1.176,-.407),(x+sign*.003,1.135,-.409),(x+.003,1.124,-.416)],[.004,.004,.004,.0004],8,width=3.2)
        for k in range(3):
            soft('latten',sp,(x,1.148+k*.013,-.413),(.0026,.0026,.0018),1)
        tube('jerkin',sp,[(sign*.117,1.197,-.37),(sign*.167,1.22,-.336),(sign*.202,1.209,-.314),(sign*.225,1.18,-.262),(sign*.22,1.175,-.207)],.009)
        buckle(sign*.183,1.212,-.326,s=.014)
    # Compass rose on a stamped circular hide escutcheon.
    o=A([.002,1.316,-.385])
    soft('boots',sp,o,(.04,.04,.008),1.)
    tube('latten',sp,[o+[.033*sin(a),.033*cos(a),-.006] for a in np.linspace(0,tau,39)],.0016)
    for i in range(8):
        a=pi*i/4
        t=.027 if i%2==0 else .018
        tube('latten',sp,[o+[0,0,-.009],o+[t*sin(a),t*cos(a),-.009]],[.004,.0002],6)
    soft('latten',sp,o+[0,0,-.011],(.006,.006,.004),1)


def sword():
    origin=A([-.235,1.519,-.192])
    axis=w.unit(A([-.58,.84,.265]))
    side=w.unit(A([axis[1],-axis[0],0.]))
    normal=np.cross(side,axis)
    def p(t,x=0,z=0):return origin+t*axis+x*side+z*normal
    tube('boots',sp,[p(t) for t in [-.971,-.928,-.6,-.05,0]],[.001,.02,.025,.032,.033],12)
    for t in [-.914,-.72,-.04]:
        tube('latten',sp,[p(t-.009),p(t+.009)],.027 if t<-.5 else .036,12)
    tube('plate',sp,[p(-.002-.035*(v/.145)**2,v) for v in np.linspace(-.145,.145,26)],.011,8)
    for sign in (-1,1):
        soft('latten',sp,p(-.037,.145*sign),(.016,.016,.016),.88)
    tube('jerkin',sp,[p(.002),p(.207)],.016,16)
    tube('bracers',sp,[p(.011+.0028*a,.016*cos(a),.016*sin(a)) for a in np.linspace(0,67,254)],.003,5)
    soft('plate',sp,p(.219),(.031,.031,.026),.72)
    soft('latten',sp,p(.221),(.023,.024,.032),1)

if __name__=='__main__':
    w.label='Kaelen'
    w.load('hero')
    w.inherit()
    w.patch=custom_patch
    w.traveller()
    w.patch=original
    reshape()
    bind_pack()
    sword()
    w.label='KaelenRanger'
    w.g['nodes'][-1]['name']=w.label
    w.save()
    d,r=parse(w.out/'KaelenRanger.glb')
    base,ref=parse(w.src/'models'/'hero.glb')
    assert d['nodes'][:53]==base['nodes'][:53]
    assert np.array_equal(r(0),ref(0))
