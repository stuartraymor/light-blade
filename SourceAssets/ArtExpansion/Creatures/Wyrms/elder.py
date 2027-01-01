"""Keel and facial shield study. Runs after crest.py with no modification to earlier variants."""
from pathlib import Path
from actions import bake
s=Path(__file__).with_name('crest.py').read_text(encoding='utf-8-sig').split('for i in range(7):')[0]
exec(s)
replace("+'Crest'", "+'Elder'")
replace("o=coil(data,body,belly,", "data=sculpt_curve(data,i);o=coil(data,body,belly,")
replace("export(names[i]+'Elder')","plates(i,o,data[-1][-1]*[1.86,1.74,1.66,1.76,1.84,1.52,1.92][i],body);export(names[i]+'Elder')")
replace("if k in (8,10) and gape>.3:","if k==9 and gape>.3:")
replace("x,y-.64,z-.045","x,y-.57,z-.045")
replace("x,y-.47,z+.068","x,y-.434,z+.058")
replace("(.719,.212,.88,.086,.102,.132","(.719,.212,.88,.076,.079,.107")
replace("(.8,.214,.913,.019,.089,.031","(.792,.214,.913,.018,.069,.023")
replace("shine=[1,.31,.024]","shine=[.83,.245,.012]")
replace("(.023,.0", "(.023,.0") if "(.023,.0" in source else None
replace("(.049", "(.049") if "(.049" in source else None
replace(".7,.389,.69,.19,.143",".7,.356,.69,.19,.118")
replace("if style in (0,6):","if style in (0,6,1):")
replace("e*.97,1.48,-.37","e*.97,1.85 if style==0 else 1.29,-.61")
replace("if style in (3,4,5,7):","if style in (3,4,5,7,0):")
replace("(.012+","(.012+") if "(.012+" in source else None
replace("(125,156,35)","(104,126,41)")
replace("(165,184,47)","(133,154,51)") if "(165,184,47)" in source else None
replace("[165,184,47]","[137,151,55]")
replace("(.05", "(.05") if "(.05" in source else None
exec(compile(source,'build.py','exec'))
def sculpt_curve(data,i):
 out=[]
 for k,(x,y,z,w) in enumerate(data):
  t=k/(len(data)-1)
  if i in (0,3,4,6):
   # Flatten the resting loops and break the rotational regularity.
   x*=1.1+.155*sin(8*t+i)
   z*=.97+.16*sin(14*t)
   if t<.765:
    y=w*.965+.035+.029*sin(18*t)
    x+=.276*cos(22*t)
   if i==0 and t>.77:
    x+=.67*sin((t-.77)*17.9)
    y*=1+.141*(t-.77)/.23
   if i==4 and t>.74:x-=.72*sin((t-.74)*10.72)
   if i==3 and t>.72:
    y*=.88
    x+=.26*sin(t*17)
   if i==6 and t>.72:y*=1.114
  if i==5:
   x*=1.39;z*=.88
   if y>1:y*=.87
  if i==1:
   x*=1.23;z*=.74
   y*=1+.25*sin(19*t)
  out.append((x,y,z,w))
 return out
def plates(style,o,s,c):
 h='head'
 def pos(x,y,z):return o+s*A([x,y,z])
 # overlapping pointed shields on the skull, oriented to the underlying cranial sections
 sec=A([[-.31,.52,.57,.07],[.0,.74,.578,.106],[.29,.83,.55,.1],[.75,.71,.44,.13],[1.21,.54,.33,.095],[1.58,.42,.24,.06],[1.71,.18,.109,.04]])
 def point(a,z,rise):
  w,d,cy=[np.interp(z,sec[:,0],sec[:,j]) for j in range(1,4)]
  return pos(sin(a)*(w+rise),cy+cos(a)*(d+rise),z)
 for j in range(15):
  for k in range(-7,8):
   a=k*.222;z=-.12+j*.122+(k%2)*.058
   if abs(a)>.86 and .36<z<1.161:continue
   if abs(a)>1.16 and z>1.23:continue
   if z>1.55:continue
   p=point(a,z,.039)
   verts=[p];tri=[];tint=[1.21]
   L=.117 if style in (3,5) else .153
   for step in (1.,1.1):
    for m in range(8):
     f=m*pi/4
     az=a+sin(f)*.138*step
     off=cos(f)*L*step
     zz=z+(off*.76 if off>0 else off*(1.27 if abs(sin(f))<.1 else .86))
     verts.append(point(az,zz,(.013 if step==1 else -.039)+.021*cos(f)))
     tint.append((.92+.17*sin(f)) if step==1 else .26)
   for m in range(8):
    a1=m+1;a2=(m+1)%8+1
    tri.extend([[0,a1,a2],[a1,a1+8,a2+8],[a1,a2+8,a2]])
   # positive Z then X winds upward
   patch(h,color(c,r(.87,1.38)),A(verts),tri,'hide',A(verts)[:,[0,2]],tint)
 for e in [-1,1]:
  for j in range(3):
   stripe(h,color(c,.53+j*.16),pos(.818*e,.292+j*.033,.567),pos(.596*e,.214+j*.054,1.208),s*.027,.88)
  for k in range(5):
   z=.22*k
   q=pos(e*(.86-.079*k),-.136,.03+z)
   tip(h,q,s*A([e*.076,-.11,-.26]),.058*s,color(c,r(1.,1.46)))
  if style in (1,6,0):
   for j in range(8):
    q=pos(e*(.45+j*.046),.378-j*.056,-.06*j)
    tip(h,q,s*A([e*.39,.31-.039*j,-1.05]),s*.112,color(c,r(.97,1.62)))
 for m in ('hide','bone'):
  for (p,n,uv,rgb,j,w),f in parts[m]:
   x,y,z=p.T
   val=np.sin(37*z+8*x)*np.cos(53*y+19*z)+.37*np.sin(101*x-67*z)
   rgb[:]=np.clip(rgb*(.95+.219*val[:,None]),0,1)
   p[:]+=n*val[:,None]*.0039
for i in range(7):
 wyrm(i)
 bake(here/('SK_'+names[i]+'Elder.glb'))
