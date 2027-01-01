"""Cinematic terrain, gear and duel review, no changes to gameplay levels."""
from pathlib import Path
import math
from math import sin,cos,hypot
import os
docdir=Path(__file__).resolve().parent
code=(docdir/'portraits.py').read_text(encoding='utf-8-sig')
exec(code.split('for j in range(4):')[0])
fog.set_editor_property('fog_density',.043)
fog.set_editor_property('fog_inscattering_luminance',u.LinearColor(.33,.39,.43,1))
dome=spawn(u.StaticMeshActor,(0,0,0))
dome.static_mesh_component.set_static_mesh(u.load_asset('/Engine/BasicShapes/Sphere'))
dome.static_mesh_component.set_material(0,u.load_asset('/Game/LightBlade/World/M_CloudbankDay'))
dome.static_mesh_component.set_cast_shadow(False)
dome.set_actor_scale3d(V(2000,2000,2000))
fog.set_editor_property('fog_cutoff_distance',70000.)
light.set_editor_property('intensity',1.25)
def terrain(x,y):
 fade=min(1,max(0,(hypot(x,y)-1.7)/18))
 return fade*(.039*y+2.84*sin(x*.077+y*.043)*sin(.123*y)+.88*cos(y*.24+x*.142)+.25*sin(.54*x+.3*y)+.22*cos(y*.78)) + .028*sin(x*2.37)*cos(y*1.79)
model('SF_RollingDowns',0,0)
def plant(name,x,y,yaw,s,depth=0):
 return model(name,x*100,-100*y,100*terrain(x,y)-depth,yaw,s)
for i in range(785):
 x=U(-16,16);y=U(-2,25)
 if abs(x+sin(y*.47)*.78)<.63 or abs(x)>6+y*.65:continue
 k=('Copper' if cos(x*.9+y*.23)+U(-.7,.8)>.22 else 'Barley') if i%5 else 'Olive'
 plant('SF_'+k+'_Far',x,y,U(-31,53),U(1.05,1.62),1.5)
for i in range(235):
 x=U(-8.2,8.2);y=U(-3.1,8.3)
 if abs(x+sin(y*.47)*.78)<U(.34,.84):continue
 if i%7==1:k=rng.choice(['SF_Heather','SF_RoseHeather','SF_Bilberry','SF_Yarrow'])
 else:k='SF_'+rng.choice(['Copper','Barley','Olive'])+('_Near' if abs(x)<3.6 and y<2.5 else '_Far')
 plant(k,x,y,U(-34,48),U(.61,1.23),1.5)
for i in range(74):
 x=U(-.75,.75);y=U(-3,9)
 plant('SF_Sedge_Far',x-sin(y*.47)*.7,y,U(-47,55),U(.28,.8))
for i in range(46):
 x=U(3.1,23)*(-1)**i;y=U(3,37)
 plant('SF_Erratic' if i%4 else 'SF_SplitStone',x,y,U(-180,180),U(.49,1.83),23)
for x,y in [(-2.43,.92),(3.31,1.14),(2.14,-.59),(-3.27,-1.13)]:
 plant('SF_Erratic',x,y,U(-120,176),.86,20)
 for j in range(5):
  plant(rng.choice(['SF_RoseHeather','SF_Blackthorn','SF_Heather']),x+U(-.57,.53),y+U(-1.1,.6),U(-125,145),U(.81,1.46))
for i in range(129):
 y=U(20,118);x=U(10+y*.15,71)*(-1)**i
 plant(rng.choice(['DuskFir','SkeldPine','FellSpruce','RidgePine','BlackFir']),x,y,U(-180,180),U(.34,.78),44)
for i in range(56):
 x=U(-96,86);y=U(117,169)
 plant('BlackFir',x,y,U(-180,180),U(.47,.85),78)
for i in range(342):
 x=U(-25,25);y=U(8,53)
 plant('SF_Barley_Far',x,y,U(-43,42),U(1.65,2.11),10)
for i in range(26):
 x=U(-27,26);y=U(27,65)
 plant('DuskFir',x,y,U(-180,180),U(.17,.36),36)
exec("exec('camera=spawn"+code.split("exec('camera=spawn")[1].split('def frame(n):')[0])
hero=model('KaelenTrail',0,0,1,183)
pose(hero,'KaelenTrail')
def flush():u.AutomationLibrary.finish_loading_before_screenshot()
flush()
def hand(weapon):
 p=hero.skeletal_mesh_component.get_socket_location('hand_r')
 u.log('HAND_R '+str(p))
 return model(weapon,p.x,p.y,p.z,25)
staff=hand('Waystaff')
flush()
take('Meadow',(-46,494,193),(67,-192,123),73)
take('TravellingKit',(-124,234,153),(0,0,119),52)
take('Heather',(-233,287,102),(-253,-110,27),61)
staff.set_actor_location(V(0,0,-2000),False,True)
wolf=model('SK_DiremawDefiant',106,-314,-5,16)
pose(wolf,'SK_DiremawDefiant')
for x,y,yaw in [(-6,5,-25),(7,8,160),(-9,14,-20)]:
 plant('VaultOak',x,y,yaw,.71,29)
for i in range(44):
 x=U(-18,18);y=U(11,38)
 plant(rng.choice(['SkeldPine','DuskFir','FellSpruce']),x,y,U(0,360),U(.62,1.04),33)
dome.static_mesh_component.set_material(0,u.load_asset('/Game/LightBlade/World/M_CloudbankNight'))
fog.set_editor_property('fog_density',.155)
fog.set_editor_property('fog_inscattering_luminance',u.LinearColor(.089,.134,.17,1))
flush()
sword=hand('WardSword')
sword.set_actor_rotation(R(roll=59,yaw=27),False)
flush()
take('BorderEncounter',(-383,321,117),(24,-127,136),61)
take('Defiant',(294,-38,123),(95,-246,159),78)
take('Snarl',(237,-25,197),(90,-236,220),53)
