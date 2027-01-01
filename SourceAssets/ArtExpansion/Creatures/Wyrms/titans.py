"""Post-capture anatomical revision of the three titan rigs."""
from pathlib import Path
src0=Path(__file__).with_name('build.py').read_text(encoding='utf-8-sig')
def fix(a,b):
 global src0
 assert a in src0,a
 src0=src0.replace(a,b)
fix("if __name__=='__main__':","if False:")
fix("export(['AbyssalDemon','HornedDemon','RamChimera'][style])","""finish(style,c,horn)
 export(['AbyssalDemon','HornedDemon','RamChimera'][style]+'Crest')""")
fix("(.378,.395,.356)","(.336,.418,.374)")
fix("(.233,.123,.189)","(.181,.102,.136)")
fix("(.229,.21,.154)","(.189,.165,.179)")
fix("(.239,.108,.193)","(.181,.099,.166)")
fix("(.178,.068,.138)","(.159,.054,.115)")
fix(".023+.024*k",".015+.023*k")
fix("z=.937-.144*(k/8)**2","z=.906-.183*(k/8)**2")
fix("2.609,z","2.582-.065*k/8,z")
fix("2.296,z-.074","2.313+.036*k/8,z-.042")
fix(".027 if k!=5 else .042,tan",".016 if k!=5 else .034,color(tan,r(.69,.9))")
fix("r(.085,.153)","r(.07,.11)")
fix(".038),.027,tan",".038),.017,color(tan,r(.56,.82))")
fix("(.059,.039,.026)","(.047,.023,.021)")
fix("2.755,.87","2.729,.864")
fix("(.203", "(.203") if "(.203" in src0 else None
fix(".119,.83)",".081,.67)")
fix("1.07 if ram else 1.66","1.07 if ram else (1.76 if wings else 1.41)+e*.27")
fix("1.26 if ram else 1.556","1.34 if ram else 1.82")
fix("1.44 if ram else 1.21","1.31 if ram else 1.07")
fix("[.68*e,2.46,.151]","[.652*e,2.438,.151]")
fix(".287),(f,elbow,w,.206)",".237),(f,elbow,w,.195)")
fix("1.47*e,3.87","1.88*e,4.05")
fix("[2.71,1.71,-.47]","[3.44,1.71,-.47]")
fix("2.89*e,3.35","3.66*e,3.38")
fix("2.21*e,3.63","2.64*e,3.74")
fix("1.01*e,3.36","1.32*e,3.54")
fix("1.58", "1.58") 
exec(compile(src0,'build.py','exec'))
def finish(style,c,horn):
 ram=style==2;wings=style==0
 h='head';ch='chest';dark=color(c,.64)
 # asymmetrical lips, nasolabial folds, hooked cheek spurs, lower gum line
 for e in (-1,1):
  L='R' if e>0 else 'L'
  for k in range(5):
   y=2.579+k*.021
   loft(h,color(c,.86+k*.061),[(.005*e,y,.916,0),(.106*e,y+.016,.884,.023),(.19*e,y-.02,.774,.029),(.291*e,y+.013,.686,.035),(.39*e,y+.073,.638,0)],10,2)
  for k in range(4):
   stripe(h,color(c,1.2),(.129*e,2.694-.029*k,.839),(.37*e,2.755-.036*k,.633),.03)
   tip(h,(e*.245,2.677-.045*k,.662),[e*(.15+.035*k),.12,-.292],.068,horn)
  loft('jaw',red,[(0,2.32,.831,0),(.112*e,2.31,.82,.031),(.166*e,2.353,.738,.043),(.181*e,2.46,.659,0)],10,3,'wet')
  loft(h,red,[(0,2.563,.896,0),(.105*e,2.55,.864,.022),(.166*e,2.542,.785,.026),(.19*e,2.47,.684,0)],10,3,'wet')
  for k in range(8):
   x=k*.022
   tip('jaw',(x*e,2.248,.84-k*.014),(e*x*.6,-r(.088,.219),-.05),.028,dark,m='hair')
  for k in range(9):
   x=k*.031
   stripe(h,color(c,r(.69,1.32)),(e*x,2.797+.42*x,.841-.37*x),(e*(x+.037),3.052-.16*x,.497),.038,.83)
  for k in range(10):
   p=A([e*(.25+k*.056),2.39+.124*sin(k*.28),.388])
   tip(ch,p,[e*.23,r(.05,.32),-.08],.083,color(horn,r(.49,.94)))
  # clavicles, tendon fans, rib striation
  for k in range(9):
   stripe(ch,color(c,r(.78,1.16)),(e*.046,2.233+.029*k,.508),(e*.614,2.37+.019*k,.386),.026,.69)
  for k in range(7):
   y=1.82+.067*k
   stripe(ch,color(c,r(.86,1.17)),(e*.123,y,.297+.019*k),(e*(.319+.054*k),y+.167,.207),.041,.63)
  if wings:
   for k in range(9):
    a=(e*.022,2.034+.067*k,.401+.09*sin(k*.312))
    stripe(ch,red,a,(e*r(.107,.438),a[1]+.085,.49),.012,m='glow')
  for k in range(7):
   tip('thigh'+L,(e*(.312+k*.037),1.34-.074*k,.273+.027*k),(e*.128,.132,-.018),.076,color(c,1.21))
  if ram:
   for k in range(310):
    t=r(0,1);x=e*r(.17,.543)
    z=.637+.074*sin(t*9)-.14*abs(x)
    tip('neck',(x,2.386+t*.549,z),(x*r(.11,.48),-r(.136,.484),r(-.045,.095)),r(.013,.03),color(c,r(.32,.97)),(.17*e,0,-.216),'hair')
   for k in range(13):
    x=e*r(.253,.864)
    tip(ch,(x,2.51,-.038),[e*.15,r(.27,.636),-.41],.086,(65,59,41))
   for k in range(4):
    stripe('snakeCoil',(135,139,53),(.266+e*.083,1.92+.012*k,1.12),(.26+e*.127,1.917+.019*k,.83),.021)
   tip('snakeCoil',(.282+.042*e,1.844,1.079),(.05*e,-.131,.28),.014,red,m='wet')
  else:
   for k in range(9):
    tip('neck',(e*(.182+.046*k),2.59,.09),[e*.17,.527-.019*k,-.44],.115,color(c,1.03))
 # break smooth cylindrical forms with coherent contour and pigment variation
 for material,blocks in parts.items():
  if material in ('glow','wet'):continue
  for (p,n,uv,rgb,j,w),faces in blocks:
   x,y,z=p.T
   detail=np.sin(x*22+y*13+np.sin(36*z))*np.sin(16*z-y*19)+.33*np.cos(53*z+x*47-y*29)
   p[:]=p+n*detail[:,None]*(.004 if material=='bone' else .0075)
   rgb[:]=np.clip(rgb*(.96+.22*detail[:,None]),0,1)
for i in range(3):titan(i)
