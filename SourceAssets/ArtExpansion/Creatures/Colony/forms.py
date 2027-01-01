def mycelium(big):
    # Overlapping bracket shelves, elliptical tooth rings and independently swaying feelers.
    hip=joint('pelvis',root,(0,.79,-.53))
    chest=joint('thorax',hip,(0,.89,-.17),'trunk')
    h=joint('head',chest,(0,.88,.49),'head')
    loft([hip,hip,chest,chest,h],raw,[(0,.81,-1.19,0),(0,.83,-.72,.37,.34),(0,.95,-.21,.54,.461),(0,.94,.294,.544,.407),(0,.814,.729,.39,.32),(0,.769,.936,.262,.237)],29,5)
    pod(h,raw,(0,.83,.737),(.388,.349,.37),'hide',26)
    for i in range(7):
        z=.74-i*.268
        y=1.078+.289*sin(.55+i*.53)
        b=h if i==0 else hip if i>=5 else chest
        width=.254+.224*sin(i*pi/6)
        for j in range(-2,3):
            x=j*.49*width
            p=vec((x,y-.063*j*j,z+.108*abs(j)))
            w=.179+.06*sin(i*pi/6)
            if second:shelf(b,p,w)
            # broad flared rear shelf with dark gills, reddish lip and mottled crown
            loft(b,tone(shell,r(.76,1.25)),[(x,y0,z0,w*a,w*d) for y0,z0,a,d in [(p[1]-.18,p[2]+.16,0,0),(p[1]-.075,p[2]+.024,.79,.47),(p[1],p[2]-.157,1.04,.35),(p[1]+.041,p[2]-.284,.76,.162),(p[1]+.061,p[2]-.34,0,0)]],16,3,'bone',.068)
            tend(b,edge,[p+[w*sin(t),.044-.064*abs(sin(t)),-.16-.15*cos(t)] for t in np.linspace(-1.44,1.44,7)],[0,.017,.018,.018,.018,.017,0],'bone',7,2)
            if not j or (abs(j)==2 and i%2==1):
                spur(b,p+[0,-.05,-.064],(.085*j,.316 if big else .183,-.324),.098,edge)
            for k in range(3):
                pod(b,tone(moss,r(.79,1.46)),p+[r(-.086,.086),.054,r(-.252,-.109)],(.043,.029,.061),'hide',8)
    # Recessed dark oral disc and fleshy rim.
    pod(h,(33,11,16),(0,.817,1.027),(.283,.246,.091),'wet',27)
    if fourth:maw(h,big)
    elif second:oral(h,big)
    for i in range(0 if second else 28):
        a=2*pi*i/28;u=vec((cos(a),sin(a),0))
        p=vec((.274*cos(a),.811+.233*sin(a),1.064))
        pod(h,(116,54,47),p,(.056,.053,.069),'wet',10)
        for j in range(2):
            spur(h,p-.052*j*u+[0,0,.017],-u*r(.089,.15)+[0,0,.083-.067*j],.021-.004*j,ivory,8,bend=(0,0,-.34))
    for s in (-1,1):
        for i in range(3 if big else 2):
            u=vec((s*.235,1.009-.196*i,.999))
            b=joint(side(s)+'Feeler'+str(i),h,u,'feel',i,s)
            tend(b,(124,57,46) if fourth else (157,74,58),[u+[s*.671*t,.186*sin(t*4+i)-t*(i-1)*.289,.214*t+.116*sin(t*pi)] for t in np.linspace(0,1,9)],[0,.054,.045,.042,.036,.025,.017,.011,0],'wet',11,3)
        for i in range(2):
            z=.455-i*1.172
            p=vec((s*.291,.89,z));q=vec((s*.695,.594,z+(-.308 if i else -.268)));v=vec((s*.773,.149,z+(.04 if i else .358)))
            k=side(s)+str(i)
            a=joint(k+'Hip',hip if i else chest,p,'leg',i,s)
            b=joint(k+'Elbow',a,q,'shin',i,s)
            f=joint(k+'Foot',b,v)
            tend([a,a,b,b],raw,[p,mix(p,q,.382),q,mix(q,v,.45),v,v+[0,-.081,.033]],[0,.196,.114,.128,.077,0],'hide',21,4)
            for j in range(8):
                ang=2*pi*j/8
                d=vec((cos(ang),0,sin(ang)))
                tend(b,tone(shell,r(.71,1.15)),[q,mix(q,v,.16)+d*.091,mix(q,v,.58)+d*.11,v],[0,.058,.032,0],'bone',9,3)
                if j%2==0:spur(b,mix(q,v,.29)+d*.08,d*.111+[0,.155,-.096],.054,edge)
            pod(f,raw,v,(.115,.087,.126))
            for j in range(-1,2):
                u=v+[j*.103,-.086,.117-.031*abs(j)]
                tend(f,raw,[v,u+[0,.036,-.04],u,u+[.011*j,-.047,.087]],[0,.053,.044,0],'hide',11,3)
                spur(f,u,(.013*j,-.057,.126),.028,edge)
            if second:
                for m in range(6):
                    u=mix(p,q,.258+m*.086)
                    spur(a,u,(s*.206,.184,-.187),.059,tone(shell,r(.82,1.27)),9)
                    tend(a,tone(raw,r(.56,1.43)),[p,mix(p,q,.34)+[.094*s,.061,m*.05-.13],mix(p,q,.64)+[.093*s,.036,m*.047-.128],q],[0,.071,.063,0],'bone',10,2)
    tail=[];ps=[]
    for i in range(9):
        p=vec((.174*sin(.55*i),.8+.092*i-.136*sin(.65*i),-.71-1.123*sin(i*.292)))
        ps.append(p);tail.append(joint('Tail'+str(i),hip if not i else tail[-1],p,'tail',i))
        if i and i<8:spur(tail[-1],p,(0,.104,-.181),.062,edge)
    tend(tail,raw,ps,[0,.181,.149,.134,.117,.084,.069,.03,0],'bone',16,4)
if animal in roster[2:4]:
    big=animal==roster[3]
    raw=(93,82,60) if big else (73,83,58)
    edge=(206,163,114);moss=(91,106,48);shell=(152,91,56) if big else (117,79,57)
    if fourth:
        raw=(96,82,59) if big else (77,81,58);shell=(126,87,52) if big else (111,83,54);edge=(158,129,83)
    mycelium(big)
    if fourth:fungal_detail(big)
    scale=1.37 if big else .89
    for k,(b,p) in bones.items():bones[k]=(b,p*scale)
    for sections in parts.values():
        for attrs,faces in sections:attrs[0][:]*=scale

def wood(golem):
    # Bundles of curling roots twist round each load bearing segment.
    def timber(b,p,q,w,count=10):
        p,q=vec(p),vec(q)
        d=unit(q-p)
        u=unit(np.cross(d,[0,0,1] if abs(d[2])<.88 else [1,0,0]));v=np.cross(d,u)
        tend(b,raw,[p,mix(p,q,.12),mix(p,q,.62),mix(p,q,.89),q],[0,w*.94,w*.79,w*.9,0],'hide',17,3)
        for j in range(count):
            angle=2*pi*j/count;phase=r(-.21,.23)
            ps=[]
            for t in np.linspace(0,1,7):
                a=angle+(.8 if golem else 1.95)*t+.183*sin(t*6+angle)
                t+=phase*(t-.5)
                ps.append(mix(p,q,t)+w*(u*cos(a)+v*sin(a))*(.74+r(-.064,.17)))
            thick=w*r(.18,.352)
            tend(b,tone(shell if j%4 else moss,r(.59,1.27)),ps,vec([0,.82,1,.68,.94,.59,0])*thick,'bone',8,2)
            if j%3==0:spur(b,ps[3],(ps[4]-ps[2])*1.15+(ps[3]-mix(p,q,.5))*.75,thick*.64,edge,8)
        if second:bark(b,p,q,w,golem)
    def twig(b,p,d,w,depth):
        v=vec(d);q=p+v
        tend(b,tone(shell,r(.8,1.2)),[p,p+v*.22,p+v*.54+vec([r(-1,1),r(-1,1),r(-1,1)])*w,q],[0,w,w*.64,0],'bone',7,2)
        if depth:
            for i in [-1,1]:
                twig(b,mix(p,q,.65 if i<0 else .83),v*.74+vec((.076*i,.071,r(-.084,.103))),w*.54,depth-1)
    hip=joint('hips',root,(0,1.16,0))
    chest=joint('chest',hip,(0,1.46,0),'trunk')
    h=joint('head',chest,(0,2.182,.201),'head')
    f=1.52 if golem else 1
    timber(hip,(0,1.03,0),(0,1.693,.025),.212*f,15)
    timber(chest,(0,1.41,.04),(0,2.27,.104),.287*f,19)
    pod(h,dark,(0,2.249,.347),(.234,.239,.206))
    for s in [-1,1]:
        for j in range(5):
            y=1.615+.107*j
            tend(chest,tone(shell,r(.79,1.37)),[(0,y-.108,.144*f),(.201*s*f,y-.031,.258*f),(.323*s*f,y+.085,.092),(.27*s*f,y+.107,-.168)],[0,.036*f*f,.05*f*f,0],'bone',12,4)
        eye(h,(s*.094,2.274,.526),.034 if golem else .055)
        stripe(h,edge,(s*.006,2.296,.551),(s*.27,2.435,.329),.059,.81,'bone')
        for j in range(6):
            x=s*(.039+.031*j)
            tend(h,tone(shell,r(.7,1.36)),[(x,2.309,.419),(x,2.169,.554-.014*j),(x*.768,2.004,.523-.021*j),(x*1.06,1.952+r(-.166,.14),.57-.012*j)],[0,.039,.026,0],'bone',9,3)
            spur(h,(x,2.305,.411-j*.033),(s*.122,.212+r(.041,.214),-.155),.071,edge)
        for j in range(3):twig(chest,vec((s*.238,2.059-.094*j,.046)),vec((s*(.31+.077*j),.221-.114*j,-.096)),.066,2)
        p=vec((s*.359*f,2.002,.049));q=vec((s*.74*f,1.556,.03));v=vec((s*.938*f,1.022,.28))
        a=joint(side(s)+'Arm',chest,p,'arm',0,s)
        b=joint(side(s)+'Elbow',a,q,'elbow',0,s)
        hand=joint(side(s)+'Hand',b,v,'claw',0,s)
        timber(a,p-[s*.114,.013,0],q,.136*f,11)
        pod(a,shell,p,(.142*f,.17*f,.154*f))
        pod(b,raw,q,(.124*f,)*3)
        timber(b,q+[0,.086,0],v,.137*f,11)
        pod(hand,shell,v,(.123*f,.142,.125*f))
        for j in range(4):
            u=v+[s*(.075-.029*j),-.057,(j-1.5)*.065*f]
            tend(hand,raw,[u,u+[.076*s,-.108,.018*j],u+[.045*s,-.237,.021*j],u+[-s*.048,-.309,.028*j],u+[-.104*s,-.269,.025*j]],[0,.046,.031,.019,0],'bone',10,3)
        spur(hand,v+[-s*.048,0,.045],(-s*.181,-.201,.087),.057,edge,bend=(-.26*s,-.43,0))
        if golem and s<0:
            end=v+([.638,-.511,.783] if second else [.816,-.542,.43])
            timber(hand,v+[-.295,.205,-.145],end,.081)
            timber(hand,mix(v,end,.63),end+[.088,-.107,.071],.207,14)
            for i in range(4):spur(hand,end+[-.211,.152,-.127],(r(.02,.26),.284,r(-.2,.19)),.086,edge)
        p=vec((s*.127*f,1.183,.012));q=vec((s*.408*f,.643,.144));v=vec((s*.53*f,.122,.024))
        a=joint(side(s)+'Thigh',hip,p,'hip',0,s);b=joint(side(s)+'Knee',a,q,'knee',0,s)
        timber(a,p,q-[0,.06,0],.146*f)
        pod(b,shell,q,(.119*f,)*3)
        timber(b,q+[0,.061,0],v-[0,.041,0],.123*f)
        pod(b,raw,v,(.139*f,.12,.172*f))
        for i in range(8):
            a=i*pi/4;d=vec((sin(a),0,cos(a)))
            tend(b,tone(shell,r(.71,1.29)),[v,v+d*.123,v+d*.209+[0,-.063,.051],v+d*.326+[0,-.093,.092],v+d*.399+[0,-.118,.14]],[0,.075,.048,.028,0],'bone',9,3)
        for j in range(16):
            u=vec([s*r(.022,.226),1.31,.162*f])
            spur(hip,u,(s*.051,r(-.559,-.234),r(.033,.138)),.03,tone(moss,r(.68,1.13)),6,'hair')
    if second:facial(h,chest,golem,f)
    if golem:eye(chest,(0,1.621,.412),.058)
if tree:
    raw=(91,77,56);shell=(151,119,83);moss=(79,98,44);edge=(198,166,116)
    glow=(251,207,46) if animal=='RootSpriggan' else (44,165,138)
    wood(animal=='TimberGolem')
    if fourth:forest_detail(animal=="TimberGolem")
    scale=1.27 if animal=='TimberGolem' else .81
    for k,(b,p) in bones.items():bones[k]=(b,p*scale)
    for sections in parts.values():
        for attrs,faces in sections:attrs[0][:]*=scale

def spider(idx):
    global raw,shell,edge,glow
    # Overall scale, walking height, abdomen width and height, leg spread, bristle count and four independent palettes.
    scale,base,w,ht,span,hairs,raw,shell,edge,glow=[
        (1.65,.9,.68,.57,1.2,149,(69,56,45),(117,96,72),(215,183,136),(233,171,54)),
        (.98,.91,.667,.69,1.01,122,(59,44,37),(168,143,110),(126,111,95),(168,211,78)),
        (.55,.62,.483,.441,1.03,452,(88,66,43),(122,102,68),(179,144,91),(253,159,46)),
        (.36,.55,.52,.5,.85,396,(83,75,46),(113,135,51),(191,176,104),(251,174,59)),
        (1.17,.81,.623,.588,.99,188,(74,76,42),(98,109,44),(169,145,94),(251,151,51)),
        (.88,.72,.51,.543,1.085,301,(69,47,41),(78,49,39),(177,121,71),(255,136,22)),
        (1.17,.66,.57,.562,1.12,96,(49,46,46),(73,68,63),(178,159,131),(165,207,242)),
        (1.09,.79,.538,.536,1.07,145,(63,39,38),(76,48,45),(174,91,71),(203,214,230))
    ][idx]
    if fourth:
        if idx==3:base+=.036
        tips={}
        shell=tone(shell,.78 if idx in (3,4) else .91);edge=tone(edge,.86);raw=tone(raw,.93)
    hip=joint('Hips',root,(0,base,-.212))
    b=joint('Abdomen',hip,(0,base,-.19),'trunk')
    chest=joint('Thorax',hip,(0,base,.057))
    h=joint('Head',chest,(0,base,.312),'head')
    l=.714 if idx!=1 else .658
    mid=vec([0,base+ht*.61,-.76])
    pod(b,shell,mid,(w,ht,l),'hide',36)
    pod(chest,raw,(0,base,.026),(.427,.338,.62),'hide',29)
    pod(h,shell,(0,base+.025,.454),(.347,.294,.356),'bone',27)
    def surface(a,t):
        v=vec([cos(a)*sin(t),sin(a)*sin(t),cos(t)])
        return mid+v*[w,ht,l],v
    if second:abdomen(b,idx,surface)
    for j in range(hairs):
        a=r(-.84,3.98);t=r(.41,2.92)
        p,v=surface(a,t)
        spur(b,p-v*.051,v*r(.068,.173)+[0,.035,-r(.036,.253)],r(.006,.016),tone(edge if j%3==0 else shell,r(.58,1.39)),5,'hair')
    for j in range(4):
        for k in range(9):
            a=-.32+k*.46;t=.76+j*.539
            p,d=surface(a,t)
            if idx==1:
                if (j+k)%3 and not fourth:
                    pod(b,dark,p-d*.05,(r(.077,.143),.083,.103),'hide',12)
            elif idx==0 and (k<2 or k>6):
                pod(b,(151,154,63),p-d*.024,(.115,.118,.152),'wet',14)
            elif idx in (0,6,7):
                stripe(b,shell,p-d*.137+[0,0,.174],p+d*.052-[0,0,.201],.183,.627,'bone',16)
                if j<3 and k%2==0:spur(b,p-d*.073,d*(.24+.075*cos(k)) +[0,.069,-.196],.084,edge)
            elif idx in (4,3):
                pod(b,tone(shell,r(.76,1.35)),p-d*.035,(.109,.088,.11),'hide',10)
            elif idx==5 and k%2==0:spur(b,p-d*.043,d*.127+[0,.131,-.219],.039,edge)
    if idx==4:
        for j in range(7):
            ps=[surface(a+.2*sin(t*6)+j*.56,t)[0] for a,t in zip(np.linspace(-.21,.38,13),np.linspace(.32,2.86,13))]
            tend(b,edge,ps,[0]+[.028]*11+[0],'bone',8,2)
            for k in range(2,11,2):spur(b,ps[k],unit(ps[k]-mid)*.12+[0,.043,-.08],.043,edge)
    for s in [-1,1]:
        # Paired pedipalps, inner fangs and hinged outer chelicerae.
        jaw=joint(side(s)+'Fang',h,(s*.127,base-.068,.678),'mandible',0,s)
        for j in range(2):
            u=vec((s*(.102+.129*j),base-.037,.671-.064*j))
            f=1 if j==0 else .79
            if fourth:continue
            pod(jaw,raw,u+[s*.016,-.083,.073],(.108*f,.136*f,.131*f),'bone',16)
            tend(jaw,edge,[u+vec([s*x,y,z])*f for x,y,z in [(0,0,0),(.037,-.129,.12),(.037,-.222,.174),(.006,-.322,.188),(-.068,-.403,.16)]],[0,.079,.053,.031,0],'bone',14,4)
            if idx==1 and j==0:
                tip=u+[-.068*s,-.396,.16]
                tend(jaw,(136,181,56),[tip,tip-[0,.034,0],tip-[0,.205,0],tip-[0,.216,0]],[0,.007,.005,0],'wet',7,2)
        for j in range(4):
            x=[.065,.174,.226,.115][j]
            y=[.082,.105,.034,.175][j]
            if fourth:x,y=eye_layout(idx,j)
            z=.454+.356*np.sqrt(max(.01,1-(x/.347)**2-((y-.025)/.294)**2))
            eye(h,(s*x,base+y,z),([.044,.028,.022,.021][j]*[.82,.87,1,.98,.89,1.04,1.19,.94][idx]) if fourth else [.05,.033,.029,.026][j]*(1.22 if idx==6 else .94))
        for j in range(6):
            u=vec((s*(.143+.029*j),base+.144,.566-.1*j))
            spur(h if j<3 else chest,u,(s*.197,.151,-.169),.058,edge)
        if idx==0:
            u=vec((s*.171,base+.141,.378))
            tend(h,edge,[u,u+[s*.074,.182,-.046],u+[s*.226,.417,-.141],u+[s*.287,.672,-.247]],[0,.143,.105,0],'bone',22,6)
            for j in range(5):
                u=vec((s*.035,base+.208,.678-.156*j))
                pod(h if j<3 else chest,shell,u,(.189,.16,.216),'bone',18)
                spur(h if j<3 else chest,u,(s*.069,.257,-.187),.083,edge)
        for i in range(4):
            p=vec((s*.256,base-.035,.362-.222*i))
            q=vec((s*(.899+.28*sin(i))*span,base+.535+.147*sin(i+idx),1.029-.723*i))
            t=vec((s*(1.26+.29*sin(i))*span,.002,1.591-1.121*i))
            if fourth:
                q[1]+=[-.084,.135,-.085,-.123,.096,-.11,-.198,.031][idx]+r(-.047,.064)
                q[0]*=1.17 if not i else 1.03
                t[0]*=1.16 if not i else 1.03
                t[2]+=r(-.158,.148)
            key=side(s)+str(i)
            width=[.145,.071,.078,.081,.089,.085,.114,.101][idx]
            if fourth:tips[key]=t
            leg(chest,key,s,i,p,q,t,width)
            if second:knee(key+"Hip",key+"Knee",s,p,q,t,width,idx)
            for a,u,v in [(key+'Hip',p,q),(key+'Knee',q,t)]:
                for j in range(22 if idx in (2,3,5) else 11):
                    pos=mix(u,v,r(.115,.76))
                    spur(a,pos,(s*r(.059,.164),r(-.15,.191),r(-.142,.143)),r(.006,.014),tone(edge,r(.58,1.13)),5,'hair')
                if idx in (0,4,7):
                    for j in range(3):
                        pos=mix(u,v,.072+.191*j)
                        spur(a,pos,(s*.142,.22,-.098),width*.41,edge,9)
    if second:skull(h,base,idx)
    if fourth:arachnid(idx,base,mid,w,ht,l,span,tips)
    for k,(b,p) in bones.items():bones[k]=(b,p*scale)
    for sections in parts.values():
        for attrs,faces in sections:attrs[0][:]*=scale
if animal in roster[6:]:spider(roster.index(animal)-6)

