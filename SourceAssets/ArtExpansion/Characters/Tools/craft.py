"""TradeTools. Author in metres, +Y along the shaft, mesh origin at the grip."""
from pathlib import Path
from math import sin,cos,pi,tau
import sys, numpy as np
folder=Path(__file__).resolve().parent
sys.path.insert(0,str(folder.parents[1]/'Forest'))
import grove as g
from grove import emit,finish,norm,Y,d
from PIL import Image
rng=np.random.default_rng(834)
X=d(0)
Z=d(pi/2)
O=np.zeros(3)
g.scene()
g.HERE=folder
def surface(name,albedo,rough,metal=0,src=None):
    k=g.material('Trade_'+name,albedo)
    mat=g.g['materials'][k]
    p=mat['pbrMetallicRoughness']
    p.update(roughnessFactor=rough,metallicFactor=metal)
    if src:
        def tex(which):
            with Image.open(g.TEX/(src+'_'+which+'.jpg')) as im:
                return g.texture('T_Trade_'+name+'_'+which,im.convert('RGB').resize((512,512),Image.Resampling.LANCZOS))
        mat['normalTexture']=dict(**tex('nor_gl'),scale=.39 if metal else .65)
        if not metal:
            p.update(baseColorTexture=tex('diff'),metallicRoughnessTexture=tex('arm'))
            mat.update(occlusionTexture=p['metallicRoughnessTexture'])
    return k
wood=surface('Hickory',(.59,.44,.31),.9,src='rough_wood')
hide=surface('Saddle',(.54,.4,.37),.92,src='fabric_leather_02')
iron=surface('Iron',(.226,.227,.226),.46,.84,'rust_coarse_01')
brass=surface('Brass',(.59,.31,.107),.29,.86,'rust_coarse_01')
linen=surface('Flax',(.45,.287,.122),.88)
stone=surface('Flint',(.192,.169,.146),.85)
jade=surface('Glaze',(.049,.169,.104),.31)
paper=surface('Vellum',(.76,.65,.39),.72)
def signed(q,p):return np.sign(q)*np.abs(q)**p

def rows(mat,path,rad,shape=1,n=24,rough=.008,tint=(1,1,1),caps=True):
    path=np.array(path,float)
    axis=norm(np.gradient(path,axis=0))
    u=X if abs(axis[0]@X)<.88 else Z
    prev=None
    v=[];uv=[];col=[];f=[]
    theta=np.linspace(0,tau,n+1)
    length=0
    for i,(p,t,r) in enumerate(zip(path,axis,rad)):
        if i:length+=np.linalg.norm(p-prev)
        prev=p
        u=norm(u-t*(t@u));b=np.cross(t,u)
        a,c=r if isinstance(r,tuple) else (r,r)
        du=np.outer(signed(np.cos(theta),shape)*a,u)
        dv=np.outer(signed(np.sin(theta),shape)*c,b)
        wav=1+rough*(np.sin(5*theta+i*.23)+.43*np.sin(9*theta-i*.45)+.36*np.cos(19*theta+i*.34))
        v.extend(p+(du+dv)*wav[:,None])
        uv.extend(np.stack([theta/tau,np.full(n+1,length*4.2)],1))
        tone=.86+.075*np.sin(theta*6+i*.54)+.072*np.sin(theta*15-i*.91)
        col.extend(np.c_[np.outer(tone,tint),np.ones(n+1)])
        if i:
            j=(i-1)*(n+1)+np.arange(n)
            f.extend(np.stack([j,j+1,j+n+1,j+1,j+n+2,j+n+1],1).reshape(-1,3))
    if caps:
        # Hard rims with dedicated planar UVs and normals.
        for start,reverse in [(0,True),(len(v)-n-1,False)]:
            k=len(v)
            v.extend(v[start:start+n]);col.extend(col[start:start+n])
            uv.extend(np.stack([.5+.5*np.cos(theta[:-1]),.5+.5*np.sin(theta[:-1])],1))
            for j in range(1,n-1):
                tri=[k,k+j,k+j+1]
                f.append(tri[::-1] if reverse else tri)
    emit(mat,v,uv,f,col)
def turn(mat,profile,p=O,axis=Y,**kw):
    rows(mat,[p+axis*t for t,*_ in profile],[tuple(r) if len(r)>1 else r[0] for t,*r in profile],**kw)
def cord(mat,path,r=.0016,n=7,**kw):
    rows(mat,path,[r]*len(path),n=n,**kw)
def ring(mat,p,r,w=.0015,axis=Y,n=36):
    a=Z if abs(axis@X)>.87 else X
    b=np.cross(axis,a)
    cord(mat,[p+r*(a*cos(t)+b*sin(t)) for t in np.linspace(0,tau,n+1)],w,7,caps=False)
def pin(p,axis=Z,r=.003,mat=brass):
    turn(mat,[(-r*.5,r),(.001,r),(.001+r*.54,r*.59),(.001+r*.61,.00019)],p,axis,n=10)
def haft(h=.226,bot=-.139):
    turn(wood,[(bot,.014),(bot+.006,.02),(bot+.024,.019),(-.084,.015),(.043,.014),(.091,.016),(h-.037,.018),(h,.016)],shape=.84)
    for y in [-.089,.067]:turn(brass,[(y,.016),(y+.002,.017),(y+.008,.017),(y+.009,.016)])
    turn(hide,[(-.082,.015),(-.074,.0165),(.062,.0165),(.067,.0155)])
    cord(hide,[Y*(t*.143-.079)+d(t*14*tau)*.0164 for t in np.linspace(0,1,287)],.0017)
    for j in range(17):
        p=Y*(j*.008-.067)+Z*.0169
        cord(linen,[p-X*.003,p+X*.003+Y*.003],.0007,4)
def grip(name,offset):
    for block in g.parts.values():
        block[1][:]=[np.asarray(points)+offset for points in block[1]]
    finish(name)
haft()
turn(iron,[(-.126,.005,.017),(-.119,.009,.023),(-.063,.026,.027),(-.032,.034,.035),(.018,.036,.037),(.064,.029,.029),(.092,.036,.036),(.096,.033,.033)],Y*.184,X,shape=.31,n=32)
turn(brass,[(.131,.019),(.138,.021),(.148,.021),(.153,.019)],shape=.6)
for s in [-1,1]:
    pin(Y*.184+s*Z*.036,s*Z,.009)
    for j in range(5):pin(X*(.035+j*.01)+Y*.185+s*Z*.031,s*Z,.0017)
finish('TT_ForgeHammer')
# Reversed inside wall and open bowl.
def vessel(mat,center,profile):
    phi=np.linspace(0,tau,49)
    P=[];uv=[];F=[];C=[]
    for i,(y,r) in enumerate(profile):
        for j,a in enumerate(phi):
            b=len(P)
            P.append(center+Y*y+d(a)*r)
            C.append([.89+.071*sin(11*a+i)]*3+[1])
            uv.append([a/tau,i*.09])
            if i and j:F.extend([b-50,b-1,b,b-50,b,b-49])
    emit(mat,P,uv,F,C)
vessel(stone,Y*.045,[(-.05,.00015),(-.05,.062),(-.045,.066),(-.034,.064),(-.028,.054),(-.021,.059),(.011,.082),(.048,.094),(.054,.091),(.054,.077),(.047,.075),(.025,.071),(.002,.056),(-.015,.024),(-.016,.00015)])
ring(brass,Y*.079,.089,.004)
ring(brass,Y*.008,.063,.002)
finish('TT_Mortar')
turn(stone,[(-.152,.006),(-.147,.021),(-.135,.027),(-.122,.031),(-.099,.025),(-.082,.016),(-.035,.013),(.049,.017),(.069,.02),(.076,.016),(.081,.004)])
for j in range(3):ring(brass,Y*(-.059+j*.005),.015)
finish('TT_Pestle')
p=X*.094
vessel(jade,p,[(-.096,.0002),(-.096,.062),(-.091,.065),(-.072,.061),(-.047,.066),(.011,.065),(.061,.059),(.079,.058),(.08,.053),(.074,.052),(.019,.058),(-.08,.054),(-.083,.0002)])
for y,r in [(-.089,.066),(.052,.061),(.078,.058),(-.064,.063)]:ring(brass,p+Y*y,r,.003)
cord(iron,[(.042,-.069,0),(.012,-.074,0),(-.004,-.059,0),(-.009,-.034,0),(-.009,.044,0),(.004,.061,0),(.041,.053,0)],.009,13)
for a in np.linspace(0,tau,18,endpoint=False):pin(p+d(a)*.065,d(a),.0034)
grip('TT_GlazedStein',X*.009)

# Drawstring purse suspended from hand loop.
turn(hide,[(-.249,.007),(-.235,.057),(-.208,.076),(-.156,.071),(-.112,.046),(-.088,.027),(-.069,.032),(-.053,.046),(-.04,.038)],rough=.116,n=51)
for y in [-.091,-.085,-.079]:ring(linen,Y*y,.028,.003)
cord(linen,[(-.025,-.084,0),(-.02,-.023,0),(-.009,.014,0),(.009,.016,0),(.019,-.031,0),(.022,-.086,0)],.004)
for s in [-1,1]:
    cord(linen,[(.021*s,-.081,0),(.043*s,-.106,.03),(.051*s,-.151,.059)],.0025)
    pin((.051*s,-.151,.058),r=.008)
grip('TT_CopperPurse',-Y*.015)
turn(wood,[(-.018,.078,.042),(-.015,.098,.051),(-.004,.101,.052),(.001,.097,.05)],p=-Y*.044,shape=.57,n=32)
cord(hide,[(-.082,-.045,0),(-.07,-.004,0),(-.044,.019,0),(.044,.019,0),(.07,-.004,0),(.082,-.045,0)],.013,11)
for s in [-1,1]:pin([s*.085,-.044,0],Y,.007)
for x in np.linspace(-.085,.085,21):
    for z in np.linspace(-.04,.04,11):
        if (x/.095)**4+(z/.048)**4>1:continue
        q=np.array([x,-.058,z])
        rows(linen,[q,q-Y*.019,q-Y*rng.uniform(.033,.048)+rng.uniform(-.003,.003,3)],[.0029,.0036,.0028],n=5,tint=rng.uniform(.57,1.,3))
grip('TT_CurryBrush',-Y*.019)
haft(.151,-.113)
turn(iron,[(.112,.018),(.138,.022),(.159,.022)])
q=[(.129-.133*cos(t),.143+.129*sin(t),0) for t in np.linspace(0,3.91,39)]
rows(iron,q,[(.009*(1-j/42),.002+.029*(1-(j/38)**3)) for j in range(39)],shape=.52,n=12)
cord(brass,[np.array(p)+Z*.0056 for p in q[1:33]],.0011)
finish('TT_HarvestHook')
# Quiver with a side grip and twelve individually fletched arrows.
p=X*.104
vessel(hide,p,[(-.295,.001),(-.289,.066),(-.231,.068),(-.018,.078),(.098,.081),(.15,.087),(.154,.081),(.146,.076),(-.24,.062),(-.26,.001)])
for y,r in [(-.279,.066),(-.257,.068),(.073,.082),(.121,.085),(.144,.088)]:ring(brass,p+Y*y,r,.004)
cord(hide,[(.031,-.09,0),(.004,-.079,0),(0,.066,0),(.028,.094,0)],.012,11)
for j in range(12):
    p0=p+d(j*2.4)*(.011*np.sqrt(j))
    p1=p0+Y*rng.uniform(.32,.42)+d(j*2.4)*.043
    v=norm(p1-p0)
    cord(wood,[p0,p1],.004,9)
    for k in range(3):
        a=k*tau/3+j
        path=[p1-v*x+d(a)*z for x,z in [(.124,.002),(.094,.007),(.034,.009),(.026,.004)]]
        rows(linen,path,[(.002,.002),(.003,.008),(.004,.009),(.002,.004)],n=7,tint=(.48,.71,.43))
    ring(brass,p1-.02*v,.004,.001,v,10)
finish('TT_Quiver')
haft(.147,-.114)
cord(wood,[(.003,-.078,0),(.021,-.161,.006),(-.029,-.259,.021),(-.019,-.453,.001),(-.048,-.731,.013),(-.034,-.916,.006),(-.026,-1.02,-.011)],.017,14)
turn(iron,[(-1.038,.012),(-1.021,.019),(-.986,.019)],p=-X*.026)
turn(brass,[(.116,.018),(.141,.026),(.153,.024),(.161,.017),(.163,.003)])
finish('TT_ThornCane')
# Cast frame lantern. The handle top is at the local grip.
p=Y*-.239
turn(iron,[(-.113,.072),(-.097,.087),(-.083,.079),(-.074,.062)],p,n=8)
turn(iron,[(.092,.073),(.098,.087),(.145,.031),(.153,.027),(.162,.012)],p,n=8)
for j in range(8):
    a=j*pi/4
    q=p+d(a)*.071
    cord(brass,[q-.083*Y,q+.099*Y],.0045)
    pin(q+.091*Y,d(a),.004)
for y in [-.044,.066]:ring(iron,p+y*Y,.072,.003,n=8)
turn(paper,[(-.075,.036),(.036,.035),(.042,.017)],p,n=24)
cord(iron,[p+Y*.038,p+Y*.064],.0019)
cord(brass,[X*(.062*cos(t))+Y*(-.093+.093*sin(t)) for t in np.linspace(-.17,pi+.17,29)],.0042)
for s in (-1,1):
    cord(iron,[X*s*.067-Y*.145,X*s*.065-Y*.113,X*s*.062-Y*.094],.008)
    pin(X*s*.062-Y*.102+Z*.007,Z,.005)
finish('TT_WatchLantern')
# Embossed folding journal.
for side in [-1,1]:
    turn(hide,[(side*.024,.08,.109),(side*.03,.081,.112)],p=X*.067,axis=Z,shape=.15,n=40)
    for x in [-.002,.135]:
        for y in [-.097,.097]:pin([x,y,.03*side],Z*side,.005)
turn(paper,[(-.024,.076,.106),(.024,.076,.106)],X*.067,Z,shape=.14,n=36)
turn(hide,[(-.108,.017,.029),(.108,.017,.029)],shape=.84)
for y in [-.088,-.067,.067,.088]:ring(brass,Y*y,.022,.0023)
ring(brass,[.072,0,.03],.036,.0025,Z)
for a in np.linspace(0,tau,8,endpoint=False):
    p=np.array([.072,0,.03])
    cord(brass,[p,p+[.03*cos(a),.03*sin(a),.002]],.0011)
finish('TT_Waybook')
g.save('TradeTools')
