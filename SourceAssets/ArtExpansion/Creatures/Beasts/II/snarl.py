import numpy as np
from math import pi,cos,sin
def snarl(name,trace,arc,fang,reach,drop,snout,width,skin,cranium,r):
    rept=name in ('HornedToad','IronhideMonitor')
    toad=name=='HornedToad';boar=name=='BriarBoar';cat=name=='ThornbackCat'
    skull=name in ('SkullHound','SkullCrawler','OssuaryHound')
    h='head';j='jaw'
    light=np.array(cranium)*1.16
    dark=np.array(cranium)*.61
    if toad:
        trace(h,skin,[(0,-.017,.075,0),(0,-.024,.183,.245,.138),(0,-.038,.264,.219,.102),(0,-.041,.303,.187,.08),(0,-.061,.338,.139,.051),(0,-.066,.36,0)],37,6)
    for s in [-1,1]:
        # Pleated muzzle and doubled frown. Continue the central nasal bone out over the eye.
        if not toad:
            trace(h,cranium,[(0,.021,.123,0),(s*.029,.082,.149,.062,.071),(.073*s,.087,.212,.045,.038),(.106*s,.097,.223,.03,.021),(.17*s,.14,.123,.026,.039),(.202*s,.156,.039,0)],15,5)
            trace(h,dark,[(0,.039,.13,0),(.032*s,.058,.222,.026),(.071*s,.054,.237,.016),(.099*s,.026,.25,.017),(.13*s,.022,.176,0)],12,3)
            for k in range(6):
                f=k/5
                z=.245+(reach-.253)*f
                y=.066-.038*f
                trace(h,light if k%2 else cranium,[(0,y-.034,z,0),(.007*s,y,z,.018),(.037*s,y-.007,z+.013,.015),(.072*s,y-.026,z+.011,.017),(.098*s,y-.063,z-.011,.012),(.074*s,y-.092,z-.036,0)],10,3)
            # Snout naris with fleshy rim instead of a bead.
            if not skull and name!='MoorlandBull':
                X=.04 if not rept else .068
                Z=reach+.025 if not rept else reach-.031
                Y=-.038 if not rept else .009
                pts=[]
                for a in np.linspace(-.82,2*pi-.44,16):
                    pts.append((s*(X+.024*cos(a)),Y+.017*sin(a)+.009*cos(a),Z+.009-.008*cos(a),.008))
                trace(h,(85,52,43) if boar else dark,pts,9,2,'hide')
                arc(h,(17,11,12),(s*(X-.014),Y-.007,Z+.011),(s*(X+.017),Y+.007,Z+.009),.015,.52,'hide')
        if skull:
            trace(h,cranium,[(s*.034,.098,.036,0),(.059*s,.129,.148,.061),(.136*s,.12,.178,.041),(.181*s,.129,.093,.026),(.203*s,.145,.038,0)],14,4)
            for k in range(3):
                v=k*.016
                arc(h,(87,67,52),(.013*s,.169-v,.155+v),(.019*s,.112-v,.214+v),.004,.73)
            arc(h,(52,29,24),(.019*s,-.08,reach+.011),(.04*s,-.005,reach-.004),.025,.643)
        if rept or boar:
            for row in range(7):
                t=row/6
                z=.071+(reach-.081)*t
                y=.195-.161*t**.658
                if toad:y+=.014
                for k in range(2):
                    x=s*(.032+k*.068)
                    arc(h,(128,111,87) if boar else (97,88,67),(x,y-.028*k,z+.033),(x*.97,y+.048-.031*k,z-.081),.041,.518,'bone',13)
            for k in range(8):
                z=.145-.031*k
                fang(h,(s*(width-.019),.018,z),(s*.068,.04,-.103),.036,(119,107,84))
        if toad:
            for k in range(2):
                x=.067*s
                arc(h,light,(x,.019,.302),(x,.058,.302),.032,.727)
                arc(h,(31,28,19),(x,.028,.327),(x,.05,.318),.017,.687)
            for k in range(7):
                arc(h,(128,119,53),(s*.182,-.018,.102-.036*k),(s*.269,-.017,.119-.036*k),r(.039,.065),.864)
            for k in range(4):
                y=-.116-k*.016
                trace(j,light if not k else skin,[(0,y,.337,.001),(.117*s,y-.016,.309,.014),(.201*s,y-.029,.245,.016),(.212*s,y-.026,.17,.02),(.165*s,y-.042,.089,0)],14,4)
        if not rept:
            # Cheek tufts, temporal ridge, beard and short muzzle fur.
            if not skull:
                for k in range(130):
                    x=r(.098,.162);y=r(-.084,.128);z=r(-.023,.152)
                    if y>.076:x*=.87
                    arc(h,np.array(skin)*r(.57,1.26),(x*s,y,z),((x+r(.025,.091))*s,y-r(.002,.059),z-r(.043,.133)),r(.003,.012),.51,'hair',6)
                for k in range(100):
                    x=r(.006,.134);z=r(.032,.179)
                    y=.183-.044*((z-.071)*8)**2-.048*(x/.124)**2
                    arc(h,np.array(skin)*r(.54,1.23),(s*x,y-.037,z),(s*(x+r(.002,.038)),y+r(.023,.066),z-r(.036,.148)),r(.004,.013),.536,'hair',6)
            for k in range(4):
                trace(h,cranium,[(.093*s,-.041,.171,0),(.121*s,-.025-k*.009,.197,.018),(.148*s,-.014-k*.006,.183,.017),(.169*s,.023-k*.008,.132,.012),(.141*s,.044,.116,0)],11,3)

