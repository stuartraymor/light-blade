"""Version V, in-memory adaptation of retained IV sources. Python fifth.py [name ...] or fifth.py --check."""
from pathlib import Path
import sys
def src(name):
    return Path(__file__).with_name(name+'.py').read_text()
def edit(s, old, new):
    assert s.count(old)==1,old
    return s.replace(old,new)
def adapt(name):
    b=edit(src('build'),"'IV' if fourth","'V' if fourth")
    f=src('forms')
    s=src('sculpt')
    w=src('write')
    if name=='GiantCentipede':
        b=edit(b,'(.106,-.033,.123),(.17,-.131,.383),(.095,-.23,.564),(-.071,-.264,.667)','(.133,-.033,.146),(.24,-.164,.439),(.222,-.249,.696),(.004,-.195,.949)')
        b=edit(b,'.115+.044*sin(k)', '.166+.027*k-.002*k*k')
        b=edit(b,'-.072-.032*k,.217+.076*k','-.074-.035*k,.221+.104*k')
        b=edit(b,'if second:crest(h,p', """if not larva:
        pod(h,(35,17,12),p+[0,-.075,.302],(.181,.135,.091),'wet',22)
        for i in range(28):
            a=2*pi*i/28
            d=vec((cos(a),sin(a),0))
            spur(h,p+[.161*d[0],-.075+.118*d[1],.343],-d*r(.056,.098)+[0,0,.077],.019,tone(edge,r(.75,1.21)),9)
    if second:crest(h,p""")
    elif name=='PearlbackLarva':
        b=edit(b,'(w*.57,w*.63,.185)', '(w*.498,w*.71,.136)')
        b=edit(b,'for k in range(4):pod(b,(182',"""for arc in range(2):
                    points=[p+[s*w*(.43+.48*cos(a)),w*(.98-.151*s*cos(a)),.141*sin(a)] for a in np.linspace(arc*pi-.22,(arc+1)*pi+.22,14)]
                    tend(b,tone(shell,1.16),points,[0]+[.035+.009*sin(j*.48) for j in range(12)]+[0],'bone',11,2)
                for k in range(4):pod(b,(182""")
        b=edit(b,'1.26*w,.057*sin(k*2)','1.4*w,.043*sin(k*2)')
    elif name=='FungalProwler':
        f=edit(f,'else .358','else .531')
        f=edit(f,'spur(f,u,(.013*j,-.057,.126),.028,edge)',"""if i:spur(f,u,(.013*j,-.057,.126),.028,edge)
                else:
                    length=.322-.064*abs(j)
                    tend(f,edge,[u,u+[.044*j,.036,.086],u+[.097*j,.024,.184],u+[.116*j,-.017,length*.92],u+[.118*j,-.052,length]],[0,.041,.033,.017,0],'bone',14,4)""")
    elif name=='SporeCrawler':
        s=edit(s,'.271 if big','.234 if big')
        s=edit(s,'.256 if big','.337 if big')
        s=edit(s,'.288,.263 if big','.257,.347 if big')
        s=edit(s,'1.13 if big','(1.18+.33*sin(7*a)+.23*abs(sin(a))) if big')
        s=edit(s,'w=r(.009,.017)','w=r(.006,.012)')
    elif name=='TimberGolem':
        f=edit(f,'.638,-.511,.783','1.048,-.389,1.067')
        f=edit(f,'-.295,.205,-.145','-.391,.146,-.338')
    elif name=='RootSpriggan':
        f=edit(f,'eye(h,(s*.094',"""for k in range(3):
            u=vec((s*(.174+.03*k),2.34,.326-.067*k))
            d=vec((s*r(.201,.439),r(.396,.673),r(-.262,.031)))
            v=u+d*.56+[s*.087,0,0]
            tend(h,shell,[u,u+d*.25,v,u+d*.75,u+d],[0,.056,.031,.015,0],'bone',11,3)
            for j in range(3):
                tip=v+vec((s*r(-.086,.27),r(.184,.399),r(-.162,.147)))
                tend(h,tone(edge,.82),[v,v+[s*.086,.09,0],tip,tip+vec((s*.056,.113,.032))],[0,.019,.011,0],'bone',8,3)
                spur(h,tip,(-s*.108,.132,-.015),.009,edge,7)
        eye(h,(s*.094""")
    f=edit(f,'if fourth:arachnid(idx,base,mid,w,ht,l,span,tips)',"""if fourth:
        arachnid(idx,base,mid,w,ht,l,span,tips)
        portrait(idx,base,surface,tips)""")
    s=edit(s,'return xx,y',"""if i==6:return [.062,.174,.245,.128][j],[.072,.105,.052,.172][j]
    return xx,y""")
    f=edit(f,'(.347,.294,.356)','(.389 if idx==6 else .347,.294,.356)')
    f=edit(f,'(x/.347)**2','(x/(.389 if idx==6 else .347))**2')
    w=edit(w,'for k in range(2):',"""# Mottled pore clusters and directional striations
lobes=noise(23,27)
field+=.135*lobes-.28*np.exp(-np.abs(noise(89,106)+lobes*.46)*18)
field+=noise(418,21)*.18 if tree else .11*noise(63,138)
for k in range(2):""")
    for module,code in [('forms',f),('write',w),('sculpt',s)]:
        b=edit(b,'Path(__file__).with_name('+('"sculpt.py"' if module=='sculpt' else repr(module+'.py'))+').read_text()',repr(code))
    return portrait_src+'\n'+b

portrait_src="""
def portrait(idx,base,surface,tips):
    rg=brush_rng.uniform
    for s in (-1,1):
        if idx==0:
            for j in range(3):
                u=vec((s*(.087+.064*j),base+.102,.689-.079*j))
                tend('Head',tone(edge,.84),[u,u+[.041*s,.147,-.026],u+[.093*s,.224,-.174],u+[.148*s,.369,-.351],u+[.215*s,.453,-.611]],[0,.088,.075,.038,0],'bone',14,4)
        if idx in (1,7):
            for row in range(2):
                for j in range(5):
                    p,d=surface(pi/2+s*(.23+row*.54+r(-.096,.096)),.87+j*.316+r(-.09,.09))
                    size=(.534-j*.084)*(1-row*.25) if idx==7 else r(.091,.201)
                    spur('Abdomen',p-d*.066,d*(size+.066)+[0,.052,-size*.86],size*.226,tone(edge,r(.75,1.38)),12,bend=(0,-.35,.16))
        if idx==3:
            for j in range(14):
                a=r(.06,1.33)
                t=r(.42,1.61)
                u=vec((s*.347*cos(a)*sin(t),base+.025+.294*sin(a)*sin(t),.454+.356*cos(t)))
                if u[1]<base+.17 and u[2]>.61:continue
                roots=u+rg(-.038,.038,(35,3))
                brush('Head',roots,rg(-.026,.026,(35,3))+[s*.026,.084,.013],tone((113,128,49),r(.55,1.3)),.006,[.022*s,-.092,.039])
        for i in range(4):
            key=side(s)+str(i)
            b=key+'Knee'
            q=bones[b][1];t=tips[key]
            if idx in (2,5):
                for j in range(7):
                    u=mix(q,t,.041+.068*j)
                    n=64 if idx==2 else 36
                    roots=u+rg(-.048,.048,(n,3))
                    brush(b,roots,rg(-.056,.056,(n,3))+[s*(.13-.009*j),.082-.018*j,-.083],tone((174,124,78) if idx==2 else edge,r(.71,1.25)),.0036,[.021*s,-.125,-.048])
            if idx in (4,5):
                for j in range(6):
                    u=mix(q,t,.091+.101*j)
                    d=vec([s*(.191-.019*j),.144,-.134+.096*(-1)**j])
                    if idx==4:
                        loft(b,tone(shell,r(1.1,1.6)),[(*(u+d*a+[0,0,.042*sin(a*pi)]),.032*f,.084*f) for a,f in [(0,0),(.27,.87),(.58,1),(.74,.73),(1,0)]],11,3,'bone')
                    elif i<2:spur(b,u,d,.034,tone(edge,1.13),10)
"""

if __name__=='__main__':
    args=sys.argv[1:]
    if '--check' in args:
        sys.argv=[__file__,'--fourth','--full']
        exec(src('verify').replace('SK_*.glb','SK_*ColonyV.glb'))
        exec(src('ground').replace('ColonyIV.glb','ColonyV.glb'))
    else:
        for subject in args or src('build').split("roster='")[1].split("'")[0].split():
            sys.argv=[__file__,subject,'--fourth']
            print(subject,flush=True)
            exec(adapt(subject),{'__file__':__file__,'__name__':'__main__','portrait_src':portrait_src})

