"""Facial anatomy, dermal armor and secondary structures."""
from math import sin,cos
import numpy as np
ivory=(198,176,139)
horn=(133,113,84)
shell=(79,62,49)
throat=(36,12,18)
blood=(122,45,47)
h='head'
j='jaw'
def carapace(loft,stripe,spur,r):
    for s,side in [(-1,'L'),(1,'R')]:
        # Paired overhanging chelicerae and curved venom fangs.
        loft(j,shell,[(.139*s,.724,.497,0),(.196*s,.714,.662,.113,.09),(.247*s,.636,.757,.095,.079),(.22*s,.542,.834,.064),(.198*s,.49,.809,0)],18,4,'bone')
        loft(j,ivory,[(.228*s,.585,.793,0),(.221*s,.532,.847,.052),(.195*s,.406,.906,.037),(.149*s,.316,.889,.019),(.089*s,.297,.827,0)],12,4,'bone')
        for i in range(5):
            a=.083*i
            stripe(h,horn,(s*.014,1.071-.037*i,.387+.041*i),(s*(.254-.026*i),.927-.018*i,.371+.059*i),.048,.59,'bone')
            spur(h,(s*.16,.986-.021*i,.297+.044*i),(.099*s,.181-.019*i,-.183),.046,ivory,9)
        for i in range(4):
            x=s*(.047+.055*i)
            z=.658-.016*i
            stripe(h,horn,(x,.849,z),(x*1.2,.975,z-.244),.048,.58,'bone')
            spur(h,(x*1.2,.921,z-.132),(.035*s,.134,-.142),.037,ivory)
            spur(j,(.196*s,.651-i*.027,.743+i*.019),(.115*s,-.05,.085),.024,horn)
        for i in range(4):
            a=side+str(i)+'_femur'
            b=a+'_tibia'
            upper=np.array([(1.084+.31*sin(i))*s,1.41-.041*i,1.16-.71*i])
            lower=np.array([(1.496+.216*sin(i))*s,.002,1.604-i*1.141])
            base=np.array([s*.241,.731,.326-.211*i])
            mix=lambda t:upper*(1-t)+lower*t
            stripe(b,shell,upper+[0,.107,0],mix(.41),.115,.78,'bone',16)
            stripe(a,horn,.52*base+.48*upper,upper+[.053*s,.077,0],.103,.87,'bone')
            stripe(b,horn,mix(.82),mix(.997),.045,.79,'bone')
            for k in range(5):
                t=k*.162+.153
                p=mix(t)
                spur(b,p,(s*(.137-.064*t),.139,.029),.032*(1.22-t),ivory,7)
                for m in range(3):
                    spur(b,p+[.031*s,.028*m,.023],(.049*s,r(-.02,.076),r(.032,.092)),.006,shell,5,'hair')
        # Interlocked scutes taper down the abdomen.
        for k in range(6):
            z=-.385-k*.147
            t=sin((k+1)*.438)
            a=.147+.294*t
            y=1.043+.237*t
            loft('hips',horn,[(0,y,z+.13,0),(.14*s,y+.043,z,.119,.087),(.7*a*s,y-.032,z-.083,.127,.081),(a*s,y-.241,z-.133,.105,.075),(a*.93*s,y-.37,z-.123,0)],13,3,'bone')
            spur('hips',(.184*s,y,z),(.122*s,.317*t,-.292),.081,horn,13)
            for m in range(3):
                spur('hips',((.191+.062*m)*s,y-.027*m,z-.052),(.108*s,.135,-.15),.036,ivory,9)
def beast(pup,loft,stripe,spur,r):
    skull=(77,54,45) if pup else ivory
    hide=(54,41,36) if pup else (85,45,43)
    # A deep mouth, tongue, gum line and exposed central incisors.
    stripe(j,blood,(0,.629,.612),(0,.544,.893),.065,.51,'wet')
    stripe(h,throat,(0,.722,.956),(0,.8,.911),.055,.78,'wet')
    for i in range(-2,3):
        spur(h,(i*.017,.724,.921),(i*.003,-.061,.015),.011,ivory,8)
        spur(j,(i*.015,.542,.888),(i*.003,.043,.01),.009,ivory,8)
    for s,side in [(-1,'l'),(1,'r')]:
        stripe(h,(15,8,10),(.012*s,.755,.965),(.044*s,.782,.952),.015,.68,'wet')
        stripe(h,throat,(.073*s,.817,.816),(.159*s,.882,.744),.033,.68,'wet')
        stripe(h,skull,(.039*s,.858,.819),(.186*s,.984,.586),.042,.62,'bone')
        stripe(h,skull,(.062*s,.791,.818),(.194*s,.803,.574),.041,.71,'bone')
        stripe(h,skull,(.017*s,.813,.89),(.064*s,.952,.682),.034,.57,'bone')
        stripe(h,blood,(.041*s,.72,.909),(.117*s,.758,.679),.024,.69,'wet')
        stripe(j,skull,(.033*s,.52,.899),(.126*s,.708,.576),.031,.73,'bone')
        for i in range(4):
            stripe(h,hide,(.083*s,.753,.738-i*.033),(.151*s,.658,.587-i*.024),.017,.71,'hide',8)
        for i in range(8):
            x=(.048+i*.008)*s
            spur(h,(x,.736+i*.005,.916-.028*i),(.006*s,-r(.049,.089),.011),.011,ivory,8)
            spur(j,(x,.535+i*.012,.889-.029*i),(.006*s,r(.039,.082),.01),.011,ivory,8)
        if pup:
            loft(h,horn,[(s*.111,.904,.64,0),(s*.153,.985,.574,.074),(s*.237,1.128,.491,.067),(s*.313,1.084,.379,.052),(s*.35,.978,.419,.038),(s*.344,.957,.521,.017),(s*.302,1.024,.541,0)],16,5,'bone')
            for i in range(84):
                z=r(-.71,.662)
                y=.886+.114*sin(z*3+.84)
                spur('hips' if z<-.22 else 'chest' if z<.45 else h,(s*r(.006,.139),y-r(.02,.09),z),(s*r(.012,.066),r(.059,.203),r(-.227,-.119)),r(.008,.024),hide,6,'hair')
        else:
            for i in range(8):
                z=-.423+i*.082
                w=.169+.086*sin(i*.37)
                loft('hips' if i<3 else 'chest',ivory,[(0,.919,z,0),(.132*s,.938,z-.023,.031),(.91*w*s,.846,z-.041,.026),(w*s,.672,z-.079,.019),(.117*s,.524,z-.154,.012),(.091*s,.52,z-.153,0)],11,4,'bone')
            for i in range(11):
                z=-.704+i*.101
                stripe('hips' if z<-.22 else 'chest',horn,(0,.895,z-.097),(.014*s,.989,z+.046),.058,.83,'bone')
        for leg,z,sign in [('f',.235,-1),('b',-.628,1)]:
            a,b,f=[leg+side+'_'+suffix for suffix in ('upper','lower','foot')]
            stripe(a,hide,(s*.174,.925,z-.03),(s*.265,.438,z+.111*sign),.074,.72)
            for k in range(7):
                stripe(a,(62+k*6,35+k*3,32+k*3),(s*(.144+.014*k),.925-.018*k,z+.071),(s*(.259+.006*k),.493,z+.091*sign),.013,.87,'hide',8)
            for k in range(3):
                stripe(a,horn,(s*.21,.836-.033*k,z-.064),(s*.245,.77-.042*k,z+.089),.015,.74,'bone',9)
            stripe(a,skull,(s*.191,.929,z+.055),(s*.292,.588,z+.082*sign),.039,.55,'bone')
            for i in range(4):
                x=s*.247+.037*(i-1.5)
                q=z-.069*sign
                stripe(b,hide,(s*.247,.388,z+.124*sign),(x,.093,q+.035),.014,.86)
                stripe(f,hide,(x,.106,q),(x,.038,q+.191),.027)
                spur(f,(x,.054,q+.153),(.012*(i-1.5),-.043,.097),.018,ivory,10,bend=(0,-.32,0))
