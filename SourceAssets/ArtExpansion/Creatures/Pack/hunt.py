"""Four-legged horde and arachnid."""
from math import sin,cos,pi
def pack(model,bones,bone,loft,stripe,spur,r,low):
    from ornament import carapace,beast
    bones.clear()
    root=bone('root',None,0,0,0)
    spider=model=='Brood'
    pup=model=='Whelp'
    body=bone('hips',root,0,.73,-.34)
    chest=bone('chest',body,0,.76,.171)
    h=bone('head',chest,0,.759,.469)
    jaw=bone('jaw',h,0,.689,.632)
    horn=(113,99,75) if spider else (164,144,116)
    raw=(79,45,45) if not spider else (52,46,41)
    fur=(43,35,32)
    dark=(31,16,18)
    glow=(255,91,29) if pup or spider else (137,210,255)
    if spider:
        loft(body,raw,[(0,.962,-1.38,0),(0,.932,-1.161,.427,.423),(0,.823,-.738,.517,.465),(0,.738,-.231,.281,.26),(0,.783,-.094,0)],30,5)
        loft(chest,fur,[(0,.734,-.51,0),(0,.759,-.18,.365,.314),(0,.777,.219,.406,.283),(0,.734,.568,0)],26,5)
        loft(h,raw,[(0,.81,.157,0),(0,.85,.354,.339,.251),(0,.744,.599,.27,.189),(0,.692,.71,0)],24,4)
        for i in range(5):
            z=.408-i*.172
            y=1.014-.011*i
            stripe(chest,(106,87,65),(0,y-.048,z+.184),(0,y,z-.208),.327,.413,'bone',22)
            spur(chest,(0,y+.038,z),(0,.362-.04*i,-.235),.104,horn)
        for s in [-1,1]:
            for i in range(4):
                stripe(h,dark,(s*(.038+i*.058),.798,.686-i*.016),(s*(.062+i*.058),.854,.636-i*.016),.044,.941,'wet')
                stripe(h,glow,(s*(.038+i*.058),.803,.704-i*.016),(s*(.049+i*.058),.84,.687-i*.016),.023,.971,'glow')
            for i in range(2):
                x=s*(.104+.119*i)
                stripe(jaw,raw,(x,.738,.54),(x,.509,.78),.087)
                spur(jaw,(x,.563,.724),(-s*.078,-.218,.023),.057,horn,bend=(-.31*s,0,-.398))
            for i in range(4):
                z=.326-.211*i
                base=(.241*s,.731,z)
                apex=((1.084+.31*sin(i))*s,1.41-.041*i,1.16-.71*i)
                end=((1.496+.216*sin(i))*s,.002,1.604-i*1.141)
                fem=bone(('L' if s<0 else 'R')+str(i)+'_femur',chest,*base)
                tib=bone(fem+'_tibia',fem,*apex)
                stripe(fem,raw,base,apex,.11)
                stripe(fem,horn,[v*.74+w*.26 for v,w in zip(base,apex)],apex,.096,.792,'bone')
                spur(fem,apex,(s*.084,.24,-.141),.048,horn)
                mix=lambda t:[v*(1-t)+w*t for v,w in zip(apex,end)]
                loft(tib,raw,[(*apex,.001),(*mix(.06),.095),(*mix(.43),.057),(*mix(.84),.033),(*end,0)],14,4)
                for j in range(7):
                    spur(tib,mix(.13+j*.097),(.117*s,.111,-.027),.026,horn,8)
                for j in range(8):
                    u=r(.35,1.5)
                    x=s*.44*cos(u)
                    stripe(body,(111,88,58),(x,.894+.398*sin(u),-.48-i*.166),(x,.938+.403*sin(u),-.742-i*.166),.081,.711,'bone')
        carapace(loft,stripe,spur,r)
        return
    loft([body,body,chest,chest],raw,[(0,.741,-.868,0),(0,.746,-.68,.169,.202),(0,.706,-.371,.111,.126),(0,.734,.044,.219,.261),(0,.826,.257,.198,.219),(0,.801,.59,0)],22,4)
    loft(h,horn if not pup else raw,[(0,.814,.327,0),(0,.861,.537,.164,.178),(0,.861,.643,.168,.153),(0,.822,.738,.124,.098),(0,.783,.834,.088,.065),(0,.756,.903,.072,.049),(0,.746,.945,0)],22,4,'bone' if not pup else 'hide')
    stripe(h,dark,(0,.706,.914),(0,.809,.872),.061,.715,'wet')
    stripe(h,dark,(0,.588,.637),(0,.787,.641),.096,.84,'wet')
    stripe(jaw,raw,(0,.694,.524),(0,.513,.898),.089,.464)
    for i in range(13):
        z=-.711+i*.092
        spur(body if z<-.208 else chest,(0,.882+.036*cos(i*.61),z),(0,.099+.122*sin(i*.252)+r(0,.054),-.206),.053,horn)
    for s,l in [(-1,'l'),(1,'r')]:
        stripe(h,dark,(s*.082,.806,.792),(s*.163,.886,.698),.055,1,'wet')
        stripe(h,glow,(s*.09,.83,.849),(s*.139,.855,.795),.019,1,'glow')
        spur(h,(s*.107,.869,.489),(.109*s,.202,-.144),.065,raw)
        if not pup:spur(h,(s*.098,.921,.628),(.102*s,.115,-.157),.044,horn)
        for i in range(9):
            for b,y,e in [(h,.721,-1),(jaw,.553,1)]:
                spur(b,((.038+.007*i)*s,y+.008*i,.891-.026*i-(.039 if e>0 else 0)),(.011*s,e*(.145 if i==2 else .074),.015),.016,horn,9)
        for i in range(7):
            z=-.368+.079*i
            w=.208+.052*sin(i*.46)
            loft(chest if i>2 else body,horn if not pup else raw,[(0,.868,z-.04,0),(.142*s,.938,z,.028),(.962*w*s,.798,z+.058,.025),(w*s,.634,z,.019),(.084*s,.527,z-.064,0)],11,3,'bone' if not pup else 'hide')
        for i in range((69 if pup else 13) if not low else 12):
            spur(chest,(r(.122,.188)*s,r(.723,.942),r(.204,.443)),(.095*s,r(-.139,.137),-.238),.012,fur,6,'hair')
        for key,z,d,parent in [('f',.235,-1,chest),('b',-.628,1,body)]:
            a=bone(key+l+'_upper',parent,s*.162,.757,z)
            b=bone(key+l+'_lower',a,s*.248,.386,z+.142*d)
            f=bone(key+l+'_foot',b,s*.247,.136,z-.069*d)
            loft([a,a,b,b,f],raw,[(s*.087,.898,z,0),(s*.18,.704,z,.105),(.236*s,.452,z+.108*d,.074),(.242*s,.377,z+.145*d,.069),(.248*s,.221,z,.048),(.25*s,.107,z-.066*d,.047),(.25*s,.041,z-.091*d,0)],17,4)
            stripe(a,raw,(s*.209,.801,z+.043),(s*.26,.386,z+.147*d),.069)
            stripe(b,horn,(s*.26,.424,z+.132*d+.059),(s*.262,.117,z-.072*d+.032),.024,.81,'bone')
            for i in range(-1,2):
                x=.249*s+i*.048
                stripe(f,raw,(x,.092,z-.069*d),(x,.044,z-.069*d+.142),.041)
                spur(f,(x,.048,z-.069*d+.112),(.017*i,-.042,.092),.022,horn)
    tail=[]
    for i in range(5):tail.append(bone('tail_'+str(i),body if not i else tail[-1],.047*i,.742+.064*i,-.69-.193*i))
    loft(tail,fur,[(0,.75,-.605,0),(0,.77,-.881,.059),(.079,.907,-1.114,.044),(.145,1.011,-1.393,.037),(.271,.932,-1.728,0)],13,5,'hair')
    beast(pup,loft,stripe,spur,r)
def gait(model,bones,write):
    clips=[]
    import numpy as np
    for name,duration,stride in [('Prowl',1.16,1),('Rush',.642,1.58),('Snap',.72,0),('Breath',2.4,0)]:
        sam=[];chan=[]
        t=np.linspace(0,1,round(duration*30)+1)
        time=write((duration*t)[:,None],'f',True)
        for b in bones:
            axis=0
            if b=='jaw':angle=11*np.cos(t*pi*2)
            elif b=='head':angle=5*np.sin(t*pi*2)
            elif b=='chest':angle=3*np.sin(t*pi*4)
            elif b.endswith('_femur') or b.endswith('_tibia'):
                phase=(-1)**(int(b[1])+int(b[0]=='L'))
                axis=1 if b.endswith('femur') else 2
                angle=stride*(phase*12*np.cos(t*2*pi) if axis==1 else (1 if b[0]=='R' else -1)*16*np.maximum(0,phase*np.sin(t*2*pi)))
            elif b.endswith(('_upper','_lower','_foot')):
                phase=1 if b[:2] in ('fl','br') else -1
                angle=phase*stride*np.cos(t*2*pi)*(-23 if b.endswith('upper') else 11)
            elif b.startswith('tail'):axis=1;angle=7*np.sin(t*2*pi-.39*int(b[-1]))
            else:continue
            if name=='Snap' and b in ('jaw','head','chest'):angle+=np.exp(-((t-.48)/.168)**2)*(-19 if b=='jaw' else 16)
            q=np.zeros((len(t),4));q[:,axis]=np.sin(np.deg2rad(angle*.5));q[:,3]=np.cos(np.deg2rad(angle*.5))
            chan.append(dict(sampler=len(sam),target=dict(node=list(bones).index(b),path='rotation')))
            sam.append(dict(input=time,output=write(q),interpolation='LINEAR'))
        clips.append(dict(name='A_'+model+'_'+name,samplers=sam,channels=chan))
    return clips
