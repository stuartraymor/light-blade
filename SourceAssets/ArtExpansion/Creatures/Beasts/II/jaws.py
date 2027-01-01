"""Additional facial anatomy in skull-local coordinates."""
from math import sin,cos,pi
import numpy as np
def details(name,trace,arc,fang,reach,drop,snout,width,skin,cranium,r):
    skull=name in ('SkullCrawler','SkullHound','OssuaryHound')
    rept=name in ('HornedToad','IronhideMonitor')
    cat=name=='ThornbackCat';boar=name=='BriarBoar'
    h='head';j='jaw'
    gums=(88,33,33) if not skull else (61,28,25)
    if name!='HornedToad':
        # Oral floor and interlocking tooth sockets, in the mobile jaw frame.
        for side in (-1,1):
            for bone in [h,j]:
                pts=[]
                start=.154 if not cat else .099
                for t in np.linspace(0,1,17):
                    x=side*(snout*.788*sin(min(t*5,1.57))+.029*t)
                    z=reach-.009-(reach-start)*t**1.26
                    y=-.096+.041*t if bone==h else -.107-drop+t**1.64*drop+.014
                    if bone==j:z-=.051;x*=.89
                    pts.append((x,y,z,.018+.0034*sin(t*49)))
                trace(bone,gums,pts,10,2,'wet')
            # Soft inner margin of the cheek with a narrower tension fold.
            for q in range(3):
                x=(width*.718-q*.013)*side
                trace([h,h,j,j],(91-q*9,35,32),[(x,-.039,.094,0),(x,-.059,.157-q*.012,.022),(x*.896,-.083-drop*.351,.166-q*.011,.014),(x*.797,-.112-drop*.616,.187-q*.019,.018),(0,-.136,.106,0)],9,3,'wet')
        if not rept:
            for side in [-1,1]:
                trace(j,(139,58,55),[(0,-.147,.106,0),(side*.017,-.11-drop*.547,.173,.029,.024),(side*.025,-.099-drop*.824,.218,.027,.022),(.016*side,-.086-drop,reach-.079,.021,.012),(0,-.086-drop,reach-.061,0)],14,4,'wet')
        for side in [-1,1]:
            # Scalloped teeth along the central incisors.
            for i in range(3):
                fang(h,(side*(.009+i*.019),-.097,reach-.019-i*.003),(side*.002,-r(.045,.063),.011),.011,(179,163,124))

