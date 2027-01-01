"""Sixth sculpt. Run python sixth.py [names] or python sixth.py --check."""
import sys
import fifth
from pathlib import Path
source=fifth.src
def patch(key):
    s=source(key)
    if key=='forms':
        # Taller orb, thin stilt legs and high rear center. Muted olive undersides.
        s=s.replace('.98,.91,.667,.69,1.01','.98,1.12,.764,.838,1.17').replace('.55,.62,.483,.441,1.03','.55,.74,.497,.469,1.17').replace('.36,.55,.52,.5,.85','.36,.61,.542,.558,.94').replace('(113,135,51)','(112,108,51)').replace('(98,109,44)','(102,94,51)').replace('(174,91,71)','(145,109,87)').replace('(168,211,78)','(203,148,64)').replace('1.19,.94][idx]','.94,.81][idx]')
        s=s.replace('    for k,(b,p) in bones.items():bones[k]=(b,p*scale)','    if animal in roster[6:]:facial_armor(idx,base,mid,w,ht,l,tips)\n    for k,(b,p) in bones.items():bones[k]=(b,p*scale)')
    elif key=='write':
        s=s.replace("albedo=texture(np.repeat((224+field*47)[:,:,None],3,2),'Hide')", """
# Warmer iron deposits and pale worn ridges, distinct from the normal field.
grit=np.tanh(field*1.53)
mineral=np.clip(field-.32,0,1)
pigment=(218+field*39+mineral*18)[:,:,None]+grit[:,:,None]*np.array([11,2,-9])
albedo=texture(pigment,'Hide')
""").replace('198+field*52','174+field*53')
    elif key=='sculpt':
        s=s.replace('def eye_layout',tools+'\ndef eye_layout')
        s=s.replace('    for k in [-1,1]:\n        ts=',"""    # Moody iris corona just inside the rim, under raised curved lids.
    if w>.026:
        for i in range(17):
            a=2*pi*i/17
            u=vec((cos(a),sin(a),0))*w
            tend(b,tone(glow,.57+.36*sin(i*2.8)),[p+u*.29+[0,0,1.44*w],p+u*.45+[0,0,1.418*w],p+u*.63+[0,0,1.297*w]],[0,.058*w,0],'wet',5,2)
    for k in [-1,1]:
        ts=""")
        s=s.replace('.437,.396,.341,.326,.436,.421,.374,.45','.507,.478,.369,.373,.471,.522,.427,.502')
        s=s.replace('count=119 if furry else 72','count=197 if furry else 110')
        s=s.replace('    # Smooth field deformation','    if animal in roster[:6]:other_detail()\n    # Smooth field deformation')
        s=s.replace("            if m=='bone':","""            if m in ('hide','bone','hair'):
                grain=np.sin(z*59+3*np.sin(x*47+y*11))+np.cos(x*51+np.sin(z*31)*2+y*31)
                fleck=np.maximum(0,np.cos(y*371+z*181)+np.sin(z*241+x*331)-1.2)
                weather=np.clip(.94+grain*.105+fleck*.39,.62,1.39)
                col*=weather[:,None]
                if animal in roster[8:12]:
                    col*=np.array([1.17,.99,.87])
            if m=='bone':""")
    return s
tools="""
def facial_armor(i,base,mid,w,ht,l,tips):
    h='Head'
    rg=brush_rng.uniform
    for s in (-1,1):
        jaw=side(s)+'Fang'
        # Grooved clypeal keels run from lips over the ocelli to the prosoma.
        for j in range(4):
            x=.018+j*.038
            u=vec([s*x,base+.161,.746-.035*j])
            k=[1.59,.81,.79,.84,1.16,.91,1.01,1.21][i]
            tend(h,tone(shell,1.25-.122*j),[u+[0,-.042,-.023],u+[.012*s,.023,.011],u+[.071*s,.122,-.089],u+[.093*s,.137,-.199],u+[.119*s,.126,-.326]],[0,.021*k,.042*k,.039*k,0],'bone',11,4)
        # Distinct articulating cheliceral segments and oily chitin blades.
        for j in range(6):
            x=s*(.069+.021*j)
            u=vec([x,base-.063,.739])
            tend(jaw,tone(edge,.47+.086*j),[u+[0,.039,-.011],u+[0,-.033,.029],u+[.026*s,-.086,.123],u+[.035*s,-.141,.136],u+[.031*s,-.219,.139]],[0,.013,.014,.011,0],'bone',8,3)
        for j in range(5):
            u=vec([s*(.119+.008*j),base-.248-.025*j,.866+.018*j])
            spur(jaw,u,(-.046*s,-.059,.031),.012,tone(edge,.76+.076*j),8)
        # Dense wheaten facial setae on stalkers, coarse sparse black bristles on armoured species.
        n=[162,217,536,516,284,467,199,248][i]
        a=rg(-.52,.74,n);theta=rg(.62,1.59,n)
        d=np.stack([s*np.cos(a)*np.sin(theta),np.sin(a)*np.sin(theta),np.cos(theta)],1)
        roots=vec([0,base+.025,.454])+d*vec([.339,.283,.348])
        brush(h,roots,d*rg(.042,.125,(n,1))+rg(-.024,.024,(n,3)),tone(shell,1.69),.0035,[s*.034,-.033,-.062])
        for j in range(4):
            key=side(s)+str(j)
            b=key+'Knee'
            q=bones[b][1];t=tips[key]
            r0=[.104,.059,.053,.06,.064,.055,.072,.069][i]
            for m in range(6):
                n=vec([s*cos(m*1.04),.13,sin(m*1.04)])
                p=q+n*r0
                tend(b,tone(edge,.56+.048*m),[q,p+[0,.072,0],mix(q,t,.092)+n*r0,mix(q,t,.198)+n*r0*.79,mix(q,t,.296)],[0,.019,.017,.014,0],'bone',7,2)
        if i in (0,6,7):
            for j in range(5):
                a=.51+j*.37
                d=vec([s*.42,.9*sin(a),cos(a)*.9])
                p=mid+d*vec([w,ht,l])
                spur('Abdomen',p-.071*d,d*[.24,.19,.19,.22,.22,.22,.32,.37][i]+[0,.083,-.18],.072,tone(edge,.86),10)
def other_detail():
    h='head'
    for s in (-1,1):
        if tree:
            # Interlocking vertical bark planes and downward root tendrils below the eyes.
            for j in range(7):
                x=s*(.019+.028*j)
                u=vec([x,2.216-.012*j,.519-.012*j])
                L=(.204 if animal=='TimberGolem' else .319)+.067*sin(j*2.45)
                tend(h,tone(shell,.89+.07*j),[u+[0,.037,-.098],u+[0,-.018,.029],u+[s*.013,-.076,.053],u+[s*.035,-L*.69,.038],u+[s*.074,-L,.019]],[0,.041,.033,.021,0],'bone',10,3)
                spur(h,u+[0,-.103,.033],(s*.07,-.119,.038),.017,tone(edge,.85),8)
        elif animal in roster[:2]:
            f=.65 if animal=='PearlbackLarva' else 1.
            p=bones[h][1]
            for j in range(5):
                u=p+vec([s*(.037+.033*j),.003,.261-.017*j])*f
                tend(h,tone(shell,1.38-.097*j),[u,u+vec([.085*s,.065,.044])*f,u+vec([.138*s,.112,-.013])*f,u+vec([.168*s,.142,-.144])*f,u+vec([.182*s,.08,-.312])*f],vec([0,.043,.055,.038,0])*f,'bone',13,4)
        else:
            # Curled, veined fleshy petals shelter the oral disc.
            for j in range(7):
                a=-1.21+.38*j
                d=vec([s*cos(a),sin(a),0])
                u=vec([0,.813,1.091])+d*(.336 if animal=='SporeCrawler' else .292)
                L=.241 if animal=='SporeCrawler' else .153
                tend(h,tone((128,63,48),1+.23*sin(j*4)),[u+[0,0,-.204],u+[0,0,-.081],u+d*.061+[0,0,.023],u+d*.071+[0,0,.089],u+d*.059+[0,0,L]],[0,.063,.043,.026,0],'wet',11,4)
"""
if __name__=='__main__':
    args=sys.argv[1:]
    fifth.src=patch
    if '--check' in args:
        sys.argv=[__file__,'--fourth','--full']
        exec(source('verify').replace('SK_*.glb','SK_*ColonyVI.glb'))
        exec(source('ground').replace('ColonyIV.glb','ColonyVI.glb'))
    else:
        for name in args or source('build').split("roster='")[1].split("'")[0].split():
            sys.argv=[__file__,name,'--fourth']
            print(name,flush=True)
            code=fifth.adapt(name).replace("'V' if fourth","'VI' if fourth")
            assert "'VI' if fourth" in code
            exec(code,{'__file__':__file__,'__name__':'__main__','portrait_src':fifth.portrait_src})