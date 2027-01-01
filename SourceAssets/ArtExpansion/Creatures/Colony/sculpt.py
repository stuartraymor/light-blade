"""Fourth study, executed inside build.py so sweeps and joints share the exporter."""
brush_rng=np.random.default_rng(seed+511)
def brush(b,roots,dirs,c,w,drift):
    # Curved tapered triangular cross sections with tip taper, three rings and a point.
    n=len(roots)
    p=vec(roots)
    d=vec(dirs)
    h=unit(d)
    u=unit(np.cross(h,np.where((abs(h[:,0])<.91)[:,None],[1,0,0],[0,1,0])))
    v=np.cross(h,u)
    rg=brush_rng.uniform
    t=np.array([0,.38,.72,1])[None,:,None]
    r0=rg(.59,1.3,(n,1,1))*w
    theta=rg(-pi,pi,(n,1))+np.arange(3)[None,:]*(2*pi/3)
    ns=u[:,None,:]*np.cos(theta)[:,:,None]+v[:,None,:]*np.sin(theta)[:,:,None]
    path=p[:,None,:]+t*d[:,None,:]+t*t*vec(drift)+t*(1-t)*u[:,None,:]*r0*4
    xyz=(path[:,:3,None,:]+ns[:,None,:,:]*(r0[:,None,:,:]*np.array([1,.67,.31])[None,:,None,None])).reshape(n,9,3)
    xyz=np.concatenate([xyz,path[:,3:]],1)
    normals=np.concatenate([np.tile(ns,(1,3,1)),h[:,None]],1)
    faces=[]
    for j in range(3):
        k=(j+1)%3
        for i in [0,3]:
            faces.extend([[i+j,i+k,i+j+3],[i+k,i+k+3,i+j+3]])
        faces.append([6+j,6+k,9])
    colors=np.clip((vec(c)/255)**2.2 *rg(.5,1.56,(n,1,1))*vec([.32]*3+[.82]*3+[1.13]*3+[1.4])[None,:,None],0,1)
    uv=rg(0,.8,(n,1,2))+vec([[.06*j,.045*i] for i in range(3) for j in range(3)]+[[.1,.173]])[None]
    js=np.zeros((n,10,4),np.uint16);js[:,:,0]=list(bones).index(b)
    ws=np.zeros((n,10,4),'f');ws[:,:,0]=1
    parts.setdefault('hair',[]).append(([item.reshape(-1,item.shape[-1]) for item in [xyz,normals,uv,colors,js,ws]],(A(faces)[None]+np.arange(n)[:,None,None]*10).reshape(-1,3)))
def eye_layout(i,j):
    # Vary median/anterior separation and posterior ocelli by species.
    xx=[.049,.137,.224,.109][j]*[1.09,.85,.97,1.09,.89,1,1.16,.91][i]
    y=[[.086,.13,.084,.192],[.055,.053,.101,.135],[.081,.096,.057,.148],
       [.08,.059,.099,.159],[.081,.134,.042,.204],[.059,.11,.056,.179],
       [.065,.07,.012,.162],[.077,.052,.102,.141]][i][j]
    return xx,y
def eye(b,p,w):
    p=vec(p)
    if tree and b=='chest':return iris(b,p,w)
    x,y,z=p
    d=vec([np.sign(x),0,0])
    mask=(42,29,19) if tree else (29,21,17)
    pod(b,mask,p,(w*1.47,w*1.22,w*1.19),'bone',15)
    pod(b,(13,12,10),p+[0,0,w*.4],(w*1.08,w,w*.97),'wet',18)
    col=glow if tree else tone(glow,.96)
    pod(b,col,p+[0,0,w*1.018],(w*.834,w*.77,w*.439),'wet',18)
    pod(b,tone(glow,1.3),p+[0,0,w*1.236],(w*.54,w*.488,w*.274),'wet',14)
    pod(b,(13,11,8),p+[0,0,w*1.366],(.18*w if tree else .327*w,.434*w,.187*w),'wet',12)
    pod(b,(255,243,206),p+w*vec([-.277,.288,1.481]),(.147*w,)*3,'wet',10)
    pod(b,(202,189,158),p+w*vec([.418,.241,1.402]),(.068*w,)*3,'wet',7)
    for k in [-1,1]:
        ts=np.linspace(-.231,3.323,9)
        tend(b,tone(shell,.87 if k<0 else 1.37),[p+w*vec([1.317*cos(t),k*1.048*sin(t)+np.sign(x)*.22*cos(t),.39+.387*sin(t)]) for t in ts],w*vec([0,.28,.38,.43,.44,.44,.38,.33,0]),'bone',9,2)
def arachnid(idx,base,mid,w,ht,l,span,tips):
    # Replace the earlier large spike bundles with finer guard hairs and shorter undercoat.
    parts.pop('hair',None)
    rg=brush_rng.uniform
    furry=idx in (2,3,4,5)
    counts=[682,478,2260,2070,1460,1710,520,680]
    n=counts[idx]
    phi=rg(-.69,3.83,n)
    ang=rg(.53,2.96,n)
    d=np.stack((np.cos(phi)*np.sin(ang),np.sin(phi)*np.sin(ang),np.cos(ang)),1)
    rootpts=mid+d*vec([w,ht,l])*.927
    brush('Abdomen',rootpts,d*rg(.095,.199 if furry else .139,(n,1))+rg(-.03,.03,(n,3)),tone(shell,1.37),.0073 if furry else .004,[0,.007,-.157 if furry else -.073])
    # Sclerotized brow and central facial keel.
    h='Head'
    for s in (-1,1):
        jaw=side(s)+'Fang'
        for k in range(2):
            f=1 if not k else [.82,.68,.68,.64,.86,.85,.67,.89][idx]
            u=vec((s*(.107+.126*k),base-.05,.661-.067*k))
            tip=[.437,.396,.341,.326,.436,.421,.374,.45][idx]
            def at(x,y,z):return u+f*vec([s*x,y,z])
            # Hollow between the basal segments, strong swollen hinge, hooked thin canine.
            tend(jaw,tone(raw,1.18),[u,at(.013,-.041,.077),at(.022,-.109,.133),at(.033,-.187,.167),at(.032,-.235,.219)],[0,.088,.099,.071,0],'bone',19,4)
            tend(jaw,tone(edge,.7 if idx!=7 else 1.02),[at(.012,-.111,.117),at(.036,-.177,.191),at(.046,-.263,.239),at(.026,-tip*.864,.251),at(-.054,-tip,.204)],[0,.063,.047,.023,0],'wet',19,4)
            for j in range(5):
                a=j*.68
                d=vec([s*cos(a),0,sin(a)])*f
                tend(jaw,tone(shell,r(.82,1.23)),[u,at(.013,-.082,.097)+d*.089,at(.023,-.132,.132)+d*.096,at(.037,-.197,.195)+d*.042],[0,.015*f,.019*f,0],'bone',7,2)
            for j in range(4):
                spur(jaw,at(.026,-.204-.025*j,.203),(-.061*s*f,-.046*f,.011),.012*f,tone(edge,.93),6)
            if idx in (1,4) and not k:
                tip=at(-.054,-tip,.204)
                length=.132 if idx==1 else .082
                tend(jaw,(136,175,58),[tip,tip+[0,-.022,0],tip+[-.003,-length,0],tip+[0,-length-.012,0]],[0,.004,.005,0],'wet',7,3)
            roots=at(.023,-.143,.131)+rg(-.065,.065,(91,3))*f
            brush(jaw,roots,rg(-.05,.05,(91,3))*f+[.062*s,-.081,.069],tone(shell,1.33),.0038,[0,-.045,-.009])
        for j in range(4):
            x=.039+.052*j
            p=vec([s*x,base+.164-.033*j,.664-.036*j])
            tend(h,tone(shell,r(.86,1.26)),[p+[0,-.04,.091],p+[.048*s,.054,.03],p+[.124*s,.117,-.063],p+[s*.194,.159,-.214]],[0,.035,.042,0],'bone',11,3)
        if idx==0:
            for j in range(4):
                p=vec([s*(.083+.053*j),base+.183,.492-.081*j])
                tend(h,tone(edge,1.02),[p,p+[.051*s,.124,-.035],p+[.167*s,.274,-.082],p+[.238*s,.394,-.164]],[0,.097,.056,0],'bone',14,4)
        for i in range(4):
            a=side(s)+str(i)+'Hip';k=side(s)+str(i)+'Knee'
            p=bones[a][1];q=bones[k][1];t=tips[side(s)+str(i)]
            for boneid,u,v in [(a,p,q),(k,q,t)]:
                count=119 if furry else 72
                roots=mix(u,v,rg(.09,.73,(count,1)))+rg(-.014,.014,(count,3))
                br=rg(-.086,.086,(count,3))+[s*.074,.069,0]
                brush(boneid,roots,br,tone(shell if idx!=1 else raw,1.42),.0045,[-s*.031,-.015,-.036])
    # Central mouth and serrated inner hooks.
    pod(h,(35,14,9),(0,base-.094,.74),(.087,.098,.085),'wet',14)
    for j in range(-4,5):
        spur(h,(j*.012,base-.113,.807),(-j*.004,-.084,.039),.009,tone(edge,.68),7)

def final_sculpt():
    # Smooth field deformation with ground exclusion, plus small crevice shading baked to color.
    scale=float(np.ptp(np.vstack([attrs[0] for sec in parts.values() for attrs,_ in sec]),axis=0).max())
    for m,sections in parts.items():
        for attrs,faces in sections:
            p,n,uv,col,j,wt=attrs
            x,y,z=(p/scale).T
            gain=np.clip((p[:,1]-.051)/.17,0,1)
            if m!='wet':
                mask=.0021*gain
                p[:,0]+=scale*mask*(np.sin(x*51+y*68+7*z)+.41*np.sin(137*x+112*z))
                p[:,1]+=scale*mask*(np.sin(z*53+y*77+13*x)+.48*np.sin(98*x+166*y))
                p[:,2]+=scale*mask*np.cos(x*48+34*z+35*y)
            if animal=='OrbSpider' and m=='hide' and len(p)>225:
                flecks=np.sin(x*61+4*np.sin(y*43))+np.cos(69*y+41*z)+.6*np.sin(83*z+5)
                col*=np.where((z<-.153)&(flecks>.67),.155,1)[:,None]
            if tree:
                # Damp moss gathers on raised surfaces and sheltered undersides.
                green=np.clip(np.cos(x*69+y*39)+np.sin(z*52+y*23)+n[:,1]*.42-1.,0,1)
                col*=1+green[:,None]*vec([-.43,.042,-.59])
            if m=='bone':
                col*=np.clip(.86+np.sin(x*216+y*143+z*99)*.13+.16*np.cos(y*52-z*72),.55,1.2)[:,None]
    points=np.concatenate([attrs[0] for sec in parts.values() for attrs,_ in sec]).astype('f')/scale
    normal=np.concatenate([attrs[1] for sec in parts.values() for attrs,_ in sec]).astype('f')
    points-=points.mean(0)
    vis=np.zeros(len(points),'f');total=vis.copy()
    for k in range(16):
        h=(k+.5)/8-1
        d=np.float32([cos(2.4*k)*np.sqrt(1-h*h),h,sin(2.4*k)*np.sqrt(1-h*h)])
        u=unit(np.cross(d,np.float32([0,1,0])));v=np.cross(d,u)
        ix=np.floor((points@u)*217+354).astype('i')
        iy=np.floor((points@v)*217+354).astype('i')
        key=ix+iy*720
        front=np.full(720*720,-5,dtype='f')
        depth=points@d
        np.maximum.at(front,key,depth)
        weight=np.maximum(0,normal@d)
        vis+=weight*np.clip(1.21-43*(front[key]-depth),0,1)
        total+=weight
    shade=np.clip(vis/np.maximum(total,.01),0,1)
    offset=0
    for m,sections in parts.items():
        for attrs,faces in sections:
            p,n,uv,col,j,wt=attrs
            ao=shade[offset:offset+len(p)]
            offset+=len(p)
            col*=((.81+.41*ao) if m=='wet' else (.44+.82*ao))[:,None]
            np.clip(col,0,1,out=col)

def maw(h,big):
    # Deep, oval, asymmetric lips and a shadowed recessed palate.
    center=vec((0,.813,1.099))
    def rim(a):
        return center+vec(((.271 if big else .257)*cos(a)*(1+.084*sin(3*a)),(.256 if big else .193)*sin(a),.023*cos(5*a)+.017*sin(2*a)))
    pod(h,(27,10,13),center,(.288,.263 if big else .206,.057),'wet',29)
    for j in range(8):
        a=2*pi*j/8
        ts=np.linspace(a-.28,a+1.056,10)
        tend(h,tone((89,41,37),r(.78,1.27)),[rim(t) for t in ts],[0,.051,.063,.059,.071,.066,.054,.051,.035,0],'wet',14,2)
        for level in range(3):
            tend(h,tone((114,58,49),r(.53,1.2)),[rim(t)+vec((cos(t),sin(t),0))*(level-.5)*.027+[0,0,.047] for t in ts],[0,.008,.013,.012,.014,.012,.011,.012,.008,0],'wet',7,2)
    for row in range(2):
        n=(48 if big else 35)-7*row
        for i in range(n):
            a=2*pi*(i+r(-.28,.28))/n
            d=vec([cos(a),sin(a),0])
            p=rim(a)+[0,0,.064-row*.033]-d*.042*row
            f=r(.066,.157)*(.81 if row else 1)*(1.13 if big else .86)
            w=r(.009,.017)
            tangent=vec([-sin(a),cos(a),.24])
            g=r(-.026,.026)
            tend(h,tone((182,143,101),r(.75,1.24)),[p-d*t*f+tangent*t*g+[0,0,.076*sin(2.97*t)-.043*t] for t in (0,.13,.34,.69,1)],[0,w,w*.817,w*.41,0],'bone',8,3)
            if row:continue
            u=p+d*.051
            tend(h,tone((107,68,49),r(.71,1.28)),[u+[0,0,-.234],u+d*.031+[0,0,-.133],u+[0,0,-.031],u-d*.041+[0,0,.012]],[0,.048,.026,0],'hide',9)
            if i%2==0:spur(h,u+[0,0,-.097],d*r(.079,.141)+[0,0,-.162],.023,tone(shell,r(.85,1.35)),8)
    for i in range(9):
        a=r(3.61,5.55)
        p=rim(a)+[0,0,.082]
        f=r(.074,.186)
        tend(h,(150,123,97),[p,p+[0,-.023,0],p+[.011,-f,.013],p+[.011,-f-.012,.013]],[0,.002,.004,0],'wet',6,2)
def fungal_detail(big):
    rg=brush_rng.uniform
    for s in (-1,1):
        for i in range(3 if big else 2):
            b=side(s)+'Feeler'+str(i)
            u=bones[b][1]
            def at(t):return u+[s*.671*t,.186*sin(t*4+i)-t*(i-1)*.289,.214*t+.116*sin(t*pi)]
            for j in range(3):
                ts=np.linspace(.036,.857,11)
                tend(b,tone((131,67,47),r(.65,1.22)),[at(t)+vec([0,sin(7*t+j*2),cos(7*t+j*2)])*(1-t)*.061 for t in ts],[0,.014,.012,.013,.01,.01,.008,.006,.005,.004,0],'wet',6)
            for j in range(9):
                t=.11+j*.079
                p=at(t)
                spur(b,p,(s*.048,(.086-t*.04)*(-1)**j,.052),.012,tone(shell,1.12),7)
        for j in range(2):
            k=side(s)+str(j)
            p=bones[k+'Hip'][1];q=bones[k+'Elbow'][1];v=bones[k+'Foot'][1]
            for b,lo,hi,f in [(k+'Hip',p,q,.139),(k+'Elbow',q,v,.093)]:
                for a in np.linspace(-1.37,1.37,7):
                    n=vec([s*cos(a),.121,sin(a)])
                    tend(b,tone(raw,r(.69,1.43)),[lo,mix(lo,hi,.23)+n*f,mix(lo,hi,.47)+n*1.18*f,mix(lo,hi,.73)+n*.79*f,hi],[0,.035,.047,.029,0],'bone',8)
                roots=mix(lo,hi,rg(.074,.67,(68,1)))
                brush(b,roots,rg(-.11,.11,(68,3))+[.141*s,.034,.024],tone(shell,1.29),.008,[-.051*s,-.054,-.025])
    for i in range(8):
        b='Tail'+str(i)
        p=bones[b][1];q=bones['Tail'+str(i+1)][1]
        for j in range(4):
            s=(-1)**j
            spur(b,mix(p,q,j*.24),(.086*s,.159-.012*i,-.214+.016*i),.038,tone(edge,r(.71,1.2)),8)
    for i in range(6):
        z=.654-i*.269
        b='head' if i==0 else 'thorax' if i<5 else 'pelvis'
        y=1.079+.289*sin(.55+i*.53)
        for s in (-1,1):
            u=vec([s*.279,y-.049,z])
            # A few stout broken spines among the delaminating plates.
            spur(b,u,[.128*s,.191 if big else .12,-.36],.074,tone(edge,r(.66,1.25)),10)
            roots=u+rg(-.066,.061,(54,3))
            brush(b,roots,rg(-.068,.068,(54,3))+[s*.09,.041,-.14],tone(moss,1.43),.006,[0,-.061,-.048])

def segment_detail(larva):
    rg=brush_rng.uniform
    h='head'
    p=bones[h][1]
    f=.68 if larva else 1.
    u=p+vec((0,-.075,.31))*f
    pod(h,(26,15,12),u,(.093*f,.082*f,.06*f),'wet',21)
    for s in (-1,1):
        jaw=side(s)+'Pincer'
        for j in range(3):
            # Tooth combs and recurved maxillae beneath the median eyes.
            v=u+vec([.068*s,.026-.047*j,0])*f
            tend(jaw,tone(shell,r(.68,1.28)),[v,v+vec([.049*s,-.041,.069])*f,v+vec([.021*s,-.084,.119])*f,v+vec([-.052*s,-.113,.152])*f],vec([0,.039,.027,0])*f,'bone',12,3)
            for i in range(4):spur(jaw,v+vec([.019*s,-.041-i*.011,.081+.016*i])*f,vec([-.044*s,-.024,.008])*f,.008*f,tone(edge,1.21),6)
        for i in range(9):
            base=p+vec([s*(.021+.024*i),.057,.273-.009*i])*f
            tend(h,tone(shell,r(.83,1.23)),[base,base+vec([.028*s,.068,.034])*f,base+vec([.071*s,.135,-.019])*f,base+vec([.107*s,.197,-.121])*f],vec([0,.029,.034,0])*f,'bone',9,2)
        roots=u+rg(-.047,.047,(81,3))*f+[s*.054*f,-.026*f,0]
        brush(h,roots,(rg(-.064,.064,(81,3))+[.061*s,-.066,.073])*f,tone(shell,1.35),.004*f,[0,-.019,.02])
        if not larva:
            for k in range(2):
                b=side(s)+'Antenna'+str(k)
                for t in np.linspace(.141,.72,9):
                    v=bones[b][1]+[s*t*.51,.36*sin(t*pi)-.221*t-k*t*.41,1.13*t]
                    m=.034*(1-.725*t)
                    pod(b,tone(shell,r(.87,1.29)),v,(m,m,m),'bone',9)
                    spur(b,v,(s*.044,.048,-.041),m*.21,edge,6)
    for i in range(7 if larva else 17):
        b='Segment%02d'%i
        u=bones[b][1]
        a=i/(6 if larva else 16)
        w=.21+.136*sin(pi*a)**.6 if larva else .306-.135*a**2
        # Swept flanges and colored growth lines trace the articulated body.
        for s in (-1,1):
            for j in range(3 if larva else 2):
                ps=[]
                for t in np.linspace(.08,1.78,9):
                    if larva:
                        ps.append(u+[s*w*(.429+.546*cos(t)),w*(.808+.631*sin(t)),.105-j*.065+.064*cos(3*t)])
                    else:
                        ps.append(u+[s*w*1.05*cos(t),w*(.19+.924*sin(t)),.12-.106*j-.041*cos(2*t)])
                tend(b,tone(shell if j%2 else edge,r(.58,.98)),ps,[0,.011,.014,.011,.014,.019,.012,.009,0],'bone',7,2)
            if larva:
                u1=u+vec((s*w*.429,w*.81,0))
                for t in np.linspace(.21,1.19,4):
                    v=u1+[s*w*.53*cos(t),w*.612*sin(t),.026]
                    pod(b,tone((145,169,63),r(.76,1.28)),v,(.017,.021,.014),'wet',9)
            else:
                hip=bones[side(s)+str(i)+'Hip'][1]
                q=bones[side(s)+str(i)+'Knee'][1]
                p=mix(hip,q,.543)
                brush(side(s)+str(i)+'Hip',p+rg(-.031,.031,(14,3)),rg(-.047,.047,(14,3))+[s*.06,.033,-.045],tone(edge,.83),.004,[0,-.037,0])
                spur(b,u+[s*w*.62,.58*w,.061],(s*.142,.12,-.293),.052,tone(shell,1.38),10)
def forest_detail(golem):
    rg=brush_rng.uniform
    h='head'
    f=1.52 if golem else 1.
    for s in (-1,1):
        # Paired bark lids blend the eyes into the woody mask. Recess beneath the cheek.
        for j in range(4):
            d=j*.022
            u=vec((.012*s,2.285+d,.551-.031*j))
            tend(h,tone(shell,r(.56,1.27)),[u,u+[.081*s,.045,.011],u+[.157*s,.073,-.013],u+[.21*s,.122,-.111],u+[.28*s,.173,-.154]],[0,.025,.039,.022,0],'bone',12,3)
            v=vec((s*(.143+.021*j),2.29,.432-.021*j))
            tend(h,tone(raw,r(.73,1.22)),[v,v+[s*.026,-.081,.049],v+[-.036*s,-.152,.094],v+[-.063*s,-.278,.082]],[0,.044,.032,0],'bone',11,3)
        for i in range(12):
            p=vec([s*(.013+.012*i),2.177,.514-.043*sin(.31*i)])
            tend(h,tone(shell,r(.63,1.16)),[p,p+[.013*s,-.056,.066],p+[-.015*s,-.135,.08],p+[.027*s,r(-.369,-.213),.093]],[0,.021,.016,0],'bone',8,2)
        n=117 if golem else 322
        u=vec([s*.081,2.179,.503])
        brush(h,u+rg(-.069,.069,(n,3)),rg(-.057,.057,(n,3))+[s*.016,-.172,.097],(93,91,47),.006,[0,-.101,-.035])
        for i in range(4 if golem else 6):
            p=vec((s*.139*f,2.03,.027))
            a=p+vec([s*(.212+.048*i),.149-.066*i,.112-.054*i])
            b=a+vec([s*.213,.213,-.088])
            c=b+vec([s*.17,.038,-.062])
            tend('chest',tone(shell,r(.71,1.07)),[p,mix(p,a,.49),a,b,c],[0,.044,.026,.016,0],'bone',8)
            for k in range(2):
                u=mix(a,b,.231+.4*k)
                spur('chest',u,(-.064*s,.149,.038),.016,edge,7)
                brush('chest',u+rg(-.016,.016,(13,3)),rg(-.038,.038,(13,3))+[.047*s,-.092,.036],(91,109,42),.006,[0,-.088,-.029])
        for b in ('Arm','Elbow','Thigh','Knee'):
            key=side(s)+b
            v=bones[key][1]
            p=bones[side(s)+{'Arm':'Elbow','Elbow':'Hand','Thigh':'Knee'}.get(b,'Knee')][1] if b!='Knee' else vec((s*.53*f,.122,.024))
            for i in range(6):
                off=vec((cos(i*1.047),.042,sin(i*1.047)))*(.13*f)
                u=mix(v,p,.37)+off*.826
                tend(key,tone(raw if i%2 else shell,r(.61,1.39)),[v,u,mix(v,p,.66)+off,p],[0,.033*f,.026*f,0],'bone',8,2)
                if i%2:brush(key,u+rg(-.019,.019,(21,3)),rg(-.06,.06,(21,3))+[.046*s,-.113,.036],(74,88,39),.006,[0,-.064,-.019])
        if golem:
            for j in range(6):
                u=vec([s*(.326+.028*j),2.089,.058])
                tend('chest',tone(shell,r(.59,1.26)),[u,u+[.122*s,.109,.049],u+[.235*s,.114,-.042],u+[.326*s,.171,-.127]],[0,.087,.051,0],'bone',13,3)

