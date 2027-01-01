"""Extend Diremaw to scarred alpha form. Authored details in local coordinates."""
def alpha(bones,loft,stripe,spur,r,cos,sin,low):
    h='head'
    # chin fringe
    for i in range(18):
        x=r(-.089,.089)
        spur('jaw',(x,1.87,r(1.075,1.142)),(x*.61,-r(.113,.201),-.071),.028,(52,43,44),7,'hair')
    for s,l in [(-1,'l'),(1,'r')]:
        a,b,f=['f'+l+'_'+q for q in ('upper','lower','foot')]
        # gingival edge, cheek tendons, orbital rims
        stripe(h,(87,37,42),(.016*s,2.117,1.229),(.146*s,2.129,1.104),.024,.86,'wet')
        stripe('jaw',(76,37,45),(.019*s,1.913,1.171),(.117*s,1.943,1.085),.02,.88,'wet')
        stripe(h,(62,49,50),(.13*s,2.169,1.052),(.218*s,2.031,.941),.037,.75)
        stripe(h,(46,39,42),(.121*s,2.254,1.069),(.194*s,2.295,1.025),.014)
        stripe(h,(93,86,91),(.148*s,2.221,1.06),(.257*s,2.27,.945),.021)
        stripe(h,(20,15,16),(.173*s,2.245,1.048),(.175*s,2.274,1.044),.005,.9,'wet')
        for i in range(6):
            x=(.046+i*.018)*s
            stripe(h,(95,89,91),(x,2.267+i*.009,1.12-i*.009),(x*1.56,2.462,.841-i*.015),.029,.79)
        for i in range(4):
            z=.974-i*.077
            spur(h,(s*(.095+.022*i),2.38+i*.031,z),(.053*s,.147,-.286),.047,(40,39,44),9,'hair')
        # growth bands and bony nodules
        for x,y,z,w in [(.68,2.365,.329,.085),(.815,2.25,.274,.064),(.625,2.215,.361,.046)]:
            spur(a,(x*s,y,z),(.137*s,.085,.072),w,(132,113,99))
        for i in range(4):
            x=1.14+.059*i
            stripe(b,(114,89,91),((x+.015)*s,2.008-i*.089,.122+i*.085),((x+.14)*s,1.862-i*.095,.05+i*.083),.028,.78)
            stripe(f,(113,102,105),((1.294+.057*i)*s,1.3,.565),((1.32+.031*i)*s,1.58,.393),.014)
        stripe('chest',(90,79,83),(.036*s,1.877,.512),(.512*s,2.136,.512),.144,1.02,'hide',22)
        for j in range(3):
            stripe('chest',(84,70,77),(.164*s,1.566+j*.107,.343+j*.06),(.394*s,1.825+j*.107,.121+j*.049),.086)
        for i in range(90 if not low else 18):
            a0=r(-.89,1.23);y=r(1.135,1.493)
            spur('hips',(s*.269*cos(a0),y,.182*sin(a0)),(s*r(.016,.116),-r(.151,.333),r(-.084,.067)),r(.026,.058),(48,43,48),6,'hair')
        # stray mane and tail guard hairs
        for i in range(186 if not low else 18):
            u=r(-.21,1.48);z=r(-.061,.81)
            spur('neck' if z>.3 else 'chest',(s*(.479-.183*z)*cos(u),2.336+.38*sin(u),z),(s*r(.01,.134),r(.06,.27)*sin(u),-r(.31,.529)),r(.007,.028),(r(44,72),49,57),5,'hair')
        for j in range(4):
            p=bones['tail_'+str(j)][1]
            for i in range(13 if not low else 3):
                u=r(-1.57,1.57)
                spur('tail_'+str(j),p+(s*.076*cos(u),.064*sin(u),-.104),(s*.112*cos(u),.101*sin(u)+.086,-r(.18,.41)),.035,(56,52,60),6,'hair')
    # asymmetric claw scars across left shoulder
    for j in range(3):
        stripe('fl_upper',(122,78,78),(-.613-j*.042,2.346,.399),(-.716-j*.034,2.147,.411-j*.013),.009,.67)
