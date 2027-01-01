"""Second sculpt after UE review. Uses the same skeleton and two motion channels as build.py."""
from pathlib import Path
import sys
source=Path(__file__).with_name('build.py').read_text(encoding='utf-8-sig')
def replace(a,b):
 global source
 assert a in source,a
 source=source.replace(a,b)
replace("if __name__=='__main__':","if False:")
replace("random.seed(719)","random.seed(719)") if "random.seed(719)" in source else None
replace("parts.clear();bones.clear();bone('root'", "random.seed(731+i);parts.clear();bones.clear();bone('root'")
replace("export(names[i])","export(names[i]+'Crest')")
replace("body,belly=colors[i]","body,belly=colors[i];body=color(body,.87 if i!=1 else .75);belly=color(belly,.86)")
replace("if style==2:turn=np.zeros_like(t)","if style==2:turn=np.full_like(t,pi/2)")
replace("a+=np.sin(lo*26)*.022","a+=np.sin(lo*26)*.031+.027*np.sin(ii*1.72+jj*2.03)")
replace("rr*1.38-.24-(.15 if ventral else .45)*arc*(1-rr)","rr*1.29-.12-(.24 if ventral else .92)*(1-abs(cc))*(1-rr)")
replace("p=a[:,None]+width*cc","""p=a[:,None]+width*cc*(1 if ventral else .88+.22*np.sin(pi*rr))
  if not ventral:
   h=.005+(.13*arc+.068*(1-abs(cc))**3)*(1-rr)**.7*(.51+.49*np.minimum(1,rr*8))
   if style==5:h*=.56
   if style in (1,2):h*=1.28""")
replace("(.48+.54*arc+.34*np.sin(rr*pi))","(.44+.47*arc+.39*np.sin(rr*pi)+.61*(rr<.21)*arc)")
replace("uniform(.78,1.12","uniform(.62,1.29")
replace("path[:,3]*.47","path[:,3]*.365")
replace("26 if style in (3,5) else 20","23 if style in (3,5) else 16")
replace("if i==5:data=", "if i==1:data=[(x*1.26,y*1.12,z*.87,w) for x,y,z,w in data]\n  if i==5:data=")
replace("if i==3:data=", "if i==4:data=[(x+.44*sin(y*1.86),y*.91,z,w*.9) for x,y,z,w in data]\n  if i==3:data=")
replace(" serpent_face(o,data[-1][-1]*1.52,body,belly,i)",""" serpent_face(o,data[-1][-1]*[1.86,1.74,1.66,1.76,1.84,1.52,1.92][i],body,belly,i)
 if i==2:snag()
 if i in (0,6):
  for k in range(6):
   for e in (-1,1):
    q=o+A([e*(.48-.027*k),.09-.044*k,.07-.071*k])
    tip('head',q,[e*r(.07,.16),-r(.44,.84),-.18],.043,(70,72,44),m='hair')""")
replace("if k==9 and gape>.3:","if k in (8,10) and gape>.3:")
replace(" for k in range(6):\n  z=.21*k",""" for e in (-1,1):
  for k in range(11):
   z=.39+.104*k
   x=e*(.814-.34*(z-.39)**1.56)
   ball(h,color(c,r(.94,1.42)),P(x,-.139+.039*z,z),A([.043,.064,.072])*s,'hide',9)
   ball(h,coal,P(x*1.045,-.082+.033*z,z),A([.016,.022,.023])*s,'wet',8)
  if style in (0,4,6):
   for k in range(4):
    q=P(e*(.16+.086*k),-.06,1.32-.17*k)
    tip(h,q,s*A([.01,-r(.17,.45),.025]),.007*s,(186,158,124),m='wet')
   tip(h,P(e*.26,.59,.21),s*A([e*.27,.36,-.71]),.146*s,color(c,1.7))
 for k in range(6):
  z=.21*k""")
replace("yaw=.011*np.sin","yaw=.003*np.sin")
replace("if j>15:pitch=.008*wave+(.045*snap if attack else 0)","if j>19:pitch=.008*wave+(.039*snap if attack else 0)")
replace('[(22,1.17),(20,.85)]','[(23,1.49),(22,1.05)]')
replace('e*1.58*sz,.18-k*.59,1.04','e*1.51*sz,.32-k*.74,.76')

replace("o+[0,-.29,.234],[.18,.162,.166],'glow'","o+[0,-.27,.259],[.197,.186,.166],'wet'")
replace('if dragon:dragon_arms()', '''if dragon:
  dragon_arms()
  for e in (-1,1):
   for j in range(9):
    tip("head",o+[e*.48,.15-j*.043,-j*.09],[e*.32,.45-.067*j,-.75],.085,(118,87,84))
   for k in range(5):
    tip("head",o+[e*.45,.24,-k*.082],[e*.126,.57,-.7],.085,(175,126,95))''')
replace("if not parent:continue","if not parent:continue")
exec(compile(source,'build.py','exec'))
def snag():
 bark=(68,52,40)
 b='root'
 loft(b,bark,[(0,-.41,0,0),(0,-.08,0,.951),(.04,.5,-.039,.743),(-.03,2,.011,.717),(.023,3.02,0,.676),(.05,3.19,0,.61),(.07,3.23,0,0)],47,3,'hide',.056)
 for k in range(35):
  a=k*2*pi/35
  def row(y,rad,w):
   t=a+.077*sin(y*3+k)
   return (sin(t)*rad,y,cos(t)*rad,w)
  loft(b,color(bark,r(.72,1.49)),[row(-.14,1.12,0),row(.18,.81,.113),row(.96,.687,.109),row(2,.683,.103),row(2.92,.636,.112),row(r(3.1,3.63),r(.53,.74),0)],9,3,'hide',.082)
  if k%4==0:loft(b,bark,[row(.67,.36,0),row(.23,.704,.191),row(.097,1.06,.151),row(-.034,r(1.4,1.9),0)],11,3)
for i in range(7):
 if len(sys.argv)==1 or str(i) in sys.argv:wyrm(i)
