"""Necropolis lineage, constructed around the Diremaw joint names."""
def necropolis(model,bones,bone,loft,stripe,spur,r,cos,sin,low):
    elk=model=='Hart'
    ghoul=model=='Griever'
    bat=model=='Vesper'
    shade=model=='Shroud'
    col=(67,46,41) if elk else (85,85,72) if ghoul else (69,60,79) if bat else (37,35,46)
    dark=(38,25,27)
    stone=(116,105,101)
    bonecol=(179,157,122) if elk else (154,148,123) if ghoul else (112,112,120) if bat else (65,62,77)
    linen=(91,74,51) if not shade else (31,30,39)
    h='head';j='jaw';c='chest';p='hips';k='neck'
    # Reposition pivots
    bones[h]=(k,bones[h][1]+[0,.12,-.017])
    bones[j]=(h,bones[j][1]+[0,.105,-.129])
    for i in range(5):del bones['tail_'+str(i)]
    for name in list(bones):
        if name.startswith(('fl','fr','bl','br','digit')):del bones[name]
    loft([p,'spine',c,c],col,[(0,1,0,0),(0,1.151,0,.261,.162),(0,1.457,.062,.122,.098),(0,1.756,.146,.212,.163),(0,2.053,.18,.317,.19),(0,2.196,.188,.291,.164),(0,2.308,.2,0)],24,4)
    loft([c,k,h],dark,[(0,2.161,-.026,0),(0,2.257,.17,.21),(0,2.365,.406,.164),(0,2.371,.64,.158),(0,2.311,.77,0)],20)
    for i in range(14):
        v=i/13
        stripe(c,bonecol,(0,1.524+.762*v,-.036),(0,1.593+.771*v,-.044),.043,1.41,'bone')
    stripe(c,bonecol,(0,1.647,.307),(0,2.097,.416),.057,.512,'bone')
    for s,l in [(-1,'l'),(1,'r')]:
        for i in range(8):
            v=i/7;w=.214+.133*sin(v*2.29);y=1.546+.071*i
            loft(c if i>=2 else 'spine',bonecol,[(0,y+.102,-.031,0),(.16*s,y+.093,.001,.026),(w*s,y+.071,.156,.025,.033),(.89*w*s,y+.009,.31,.022),(.44*w*s,y-.049,.371,.021),(.01*s,y+.063,.31+.094*v,.008)],11,3,'bone')
        for i in range(13):
            y=r(1.334,1.82);x=r(.044,.213)
            stripe('spine',col,(s*.057,y-.125,.112),(s*x,y+.226,.214),r(.011,.029),1.31)
        stripe(c,bonecol,(.006*s,2.082,.383),(.426*s,2.239,.238),.038,.816,'bone')
        for i in range(9):
            stripe(k,col,(s*r(.12,.38),2.216,r(.036,.279)),(s*r(.072,.146),2.409,.679),r(.022,.062),.72)
        for i in range(35 if not low else 10):
            u=r(-1.54,1.54)
            spur(p,(.224*s*cos(u),1.256+r(-.031,.051),.152*sin(u)),(s*r(.073,.155),-r(.228,.606),.136*sin(u)),r(.019,.043),linen,7,'hair')
        # hanging arms with twisted flexor tendons
        a=bone('f'+l+'_upper',c,.399*s,2.21,.179)
        b=bone('f'+l+'_lower',a,.792*s,1.762,.059)
        f=bone('f'+l+'_foot',b,.967*s,1.061,.312)
        loft([a,a,b,b,f,f],col,[(.208*s,2.203,.149,0),(.418*s,2.208,.15,.153),(.562*s,2.003,.126,.098),(.792*s,1.771,.046,.081),(.87*s,1.535,.116,.099),(.969*s,1.096,.302,.047),(.969*s,1.018,.34,.086,.047),(.974*s,.941,.358,0)],17,4)
        stripe(a,bonecol,(.421*s,2.251,.266),(.811*s,1.763,.123),.039,.73,'bone')
        for i in range(7):
            stripe(b,col,((.781+.02*i)*s,1.746,.095),((.921+i*.016)*s,1.068,.355),.018,.684)
        for i in range(4):
            spur(a,((.343+.048*i)*s,2.283-.018*i,.14),(.107*s,r(.103,.255),-.138),.041,bonecol)
        for i in range(5):
            x=(.966+(i-2)*.042)*s; y=.992+.009*(i-2)**2
            digit=bone('digit_'+l+str(i),f,x,y,.361)
            e=(x+.032*(i-2)*s,y-.196+.014*abs(i-2),.467)
            loft(digit,col,[(x,y+.071,.299,0),(x,y,.361,.027),(x+.022*(i-2)*s,y-.092,.392,.018),(*e,.026),(e[0],e[1]-.037,.486,0)],9,3)
            spur(digit,e,(-.052*s,-.163,.117),.026,bonecol,bend=(0,.303,.382))
        t=bone('b'+l+'_upper',p,.159*s,1.168,0)
        g=bone('b'+l+'_lower',t,.397*s,.69,.266)
        q=bone('b'+l+'_foot',g,.445*s,.214,-.084)
        loft([t,t,g,g,q,q],col,[(s*.149,1.248,-.09,0),(.187*s,1.067,.04,.127),(.316*s,.852,.193,.104),(.39*s,.68,.238,.083),(.439*s,.532,.061,.084),(.443*s,.242,-.095,.05),(.449*s,.073,.052,.084),(.449*s,.039,.151,0)],17,4)
        stripe(t,col,(.122*s,1.139,.068),(.394*s,.69,.33),.079)
        stripe(g,bonecol,(.393*s,.747,.301),(.451*s,.201,-.034),.031,.87,'bone')
        for i in range(-2,3):
            x=.451*s+i*.039
            stripe(q,col,(x,.109,.009),(x+.014*i,.042,.233-.014*abs(i)),.038)
            spur(q,(x+.013*i,.052,.182-.012*abs(i)),(.015*i,-.049,.118),.023,bonecol)
        if elk:
            loft(h,bonecol,[(.068*s,2.427,.696,0),(.169*s,2.571,.634,.062),(.348*s,2.695,.556,.048),(.667*s,2.757,.481,.042),(.857*s,2.944,.312,.025),(.836*s,3.134,.338,.013),(.788*s,3.218,.411,0)],16,4,'bone')
            for i in range(4):
                x=.232+i*.168; y=2.622+.076*i; z=.612-.074*i
                loft(h,bonecol,[(x*s,y-.044,z,0),(x*s,y+.021,z,.035),((x-.068)*s,y+.146,z+.031,.027),((x-.037)*s,y+r(.237,.361),z+r(.036,.18),.013),((x+.021)*s,y+.423,z+.214,0)],12,4,'bone')
            spur(h,(.462*s,2.717,.521),(.32*s,.038,.228),.035,bonecol)
        elif ghoul:
            for i in range(35 if not low else 10):
                spur(h,(s*r(.124,.177),2.458,r(.562,.81)),(s*r(.014,.112),-r(.287,.631),-.148),r(.009,.026),dark,6,'hair')
        elif shade:
            for i in range(46 if not low else 15):
                u=r(0,1.57)
                spur(h,(s*.228*cos(u),2.32+.291*sin(u),r(.496,.751)),(s*r(.104,.356),-r(.342,.699),-.304),r(.043,.102),linen,7,'hair')
        elif bat:
            spur(h,(.114*s,2.464,.597),(.157*s,.281,-.136),.073,stone)
            wing=bone('wing_'+l,c,s*.273,2.148,.061)
            origin=(.262*s,2.131,.065)
            wrist=(1.043*s,2.969,-.423)
            stripe(wing,col,origin,wrist,.082)
            spur(wing,wrist,(.069*s,.214,.076),.056,bonecol)
            edge=[origin,(.607*s,1.689,-.317),(1.244*s,1.758,-.686),(1.854*s,1.976,-.762),(2.332*s,2.512,-.829)]
            for i,end in enumerate(edge[1:]):
                stripe(wing,col,wrist,end,.043)
                prev=edge[i]
                for jn in range(24):
                    fr=jn/24
                    v=[end[j]*fr+prev[j]*(1-fr) for j in range(3)]
                    v[1]+=.216*sin(fr*3.14)
                    stripe(wing,(97,56,57),wrist,v,.036,.497,'hide',7)
    # ossified head and recessed sockets
    length=1.044 if elk else .954
    loft(h,bonecol,[(0,2.401,.418,0),(0,2.427,.581,.19,.173),(0,2.397,.733,.173,.167),(0,2.323,.841,.107,.105),(0,2.27,length,.089,.054),(0,2.258,length+.024,0)],24,4,'bone')
    stripe(h,dark,(0,2.284,length+.012),(0,2.371,length-.067),.046,.647,'wet')
    stripe(h,dark,(0,2.011,.797),(0,2.297,.799),.096,.804,'wet')
    for s in [-1,1]:
        stripe(h,dark,(.036*s,2.353,.855),(.154*s,2.426,.795),.066,1,'wet',18)
        stripe(h,(255,194,91),(.071*s,2.375,.886),(.112*s,2.406,.865),.019,.916,'glow')
        stripe(h,bonecol,(.015*s,2.427,.873),(.176*s,2.49,.752),.047,.84,'bone')
        stripe(h,bonecol,(.058*s,2.293,.882),(.178*s,2.369,.758),.038,.96,'bone')
        loft(j,bonecol,[(.112*s,2.277,.692,0),(.108*s,2.201,.739,.035),(.088*s,2.082,.792,.029),(.064*s,2.025,length-.067,.034),(0,2.024,length-.041,.031),(-.018*s,2.033,length-.043,0)],13,3,'bone')
        for i in range(8):
            u=i/7
            for b,y,e in [(h,2.238,-1),(j,2.039,1)]:
                spur(b,(s*(.012+.078*sin(2*u)),y+.046*u,length-.168*u*u-(.047 if e>0 else 0)),(0,e*(.102 if i==4 else .055),.014),.013,bonecol,8)
