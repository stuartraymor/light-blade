"""Offscreen UE 5.9 review captures of imported, animated monsters."""
import os
from pathlib import Path
base=Path(__file__).resolve().parent
scene=(base/'portraits.py').read_text(encoding='utf-8-sig').split('def frame(n):')[0]
scene=scene.replace('range(38)','range(8)').replace('U(517,997)','U(930,1220)').replace('U(-965,-264)','U(-1590,-1400)').replace('255,231,204','253,235,209').replace('158,208,255','156,208,244').replace('U(176,623)','U(365,855)').replace('U(75,228)','U(368,558)').replace('range(28)','range(52)').replace('U(-3610,-1000)','U(-3610,-1360)').replace('U(-2100,1600)','U(-2640,2340)').replace('U(-2460,-1160)','U(-2900,-1960)')
scene=scene.replace('range(-3,4)','range(-6,7)').replace('range(4):','range(6):').replace('U(-2200,2200)','U(-3000,3000)').replace('U(.52,1.1)','U(.8,1.55)').replace('6.5,','6.9,').replace('6.4,','8.4,')
if os.getenv('ART_SET','').startswith('Fourth'):
 scene=scene.replace('253,235,209','250,225,189').replace('156,208,244','130,202,255').replace('8.4,','10.3,').replace('147,181,224','155,186,207')
exec(scene)
for i in range(30):
 x=-U(1150,2240)
 y=U(-1550,770)
 model(rng.choice(['DuskFir','FellSpruce','SkeldPine']),x,y,-18,U(0,360),U(.84,1.29))
for i in range(40):
 model('SF_Erratic',-U(700,1410),U(-1100,250),-33,U(0,360),U(.64,1.34))
for i in range(80):
 model(rng.choice(['SF_Sedge_Near','SF_Bilberry','SF_RoseHeather']),U(-575,575),U(-858,-388),0,U(0,360),U(.8,1.4))
if os.getenv('ART_SET','').startswith('Fourth'):
 fog.set_editor_property('fog_density',.29)
 fog.set_editor_property('fog_height_falloff',.15)
 fog.set_editor_property('fog_inscattering_luminance',u.LinearColor(.19,.274,.31,1.))
 fog.set_editor_property('start_distance',360.)
 for i in range(50):
  model('SF_Bilberry' if i%3 else 'SF_Sedge_Near',-U(389,756),U(-388,315),0,U(0,360),U(.83,1.55))
for loc,power,tint in [((312,465,316),4.3,(255,205,161)),((-366,-125,421),6.8,(136,199,244))]:
 lamp=spawn(u.PointLight,loc).get_editor_property("light_component")
 lamp.set_editor_property("intensity",power)
 lamp.set_editor_property("light_color",u.Color(*tint,255))
 lamp.set_editor_property("attenuation_radius",960.)
 lamp.set_editor_property("source_radius",61.)
 lamp.set_editor_property("cast_shadows",False)
out=base/'Captures'/'Menagerie'
out.mkdir(exist_ok=True)
for n in os.environ['ART_NAMES'].split(','):
 if n not in paths:
  matches=[v for v in allpaths if '/'+n+'/SkeletalMeshes/' in v and isinstance(u.load_asset(v),u.SkeletalMesh)]
  if len(matches)!=1:
   u.log_error('Missing '+n);continue
  paths[n]=matches[0]
 a=model(n,0,0,0,0)
 center,e=a.get_actor_bounds(False)
 sc=a.skeletal_mesh_component
 pose(a,n)
 u.AutomationLibrary.finish_loading_before_screenshot()
 p=sc.get_socket_location('head')
 for key in ['headVI','headV','headIV','headII','headIII','Head','skull']:
  if p.z<=0:p=sc.get_socket_location(key)
 u.log('SPECIMEN '+n+' '+str((center,e,p)))
 angle=.38
 if any(x in n for x in ['Hound','Cat','Hound','Spider','Toad','Skulker','Ridgeback','Bull','Imp','Crawler','Monitor','Boar','Centipede','Larva','Widow']):angle=.79
 if any(x in n for x in ['Rootcoil','Python','Viper','Dragon','Constrictor']):angle=.57
 if 'Demon' in n or 'Warden' in n:angle=.25
 extent=e.x*abs(math.cos(angle))+e.y*abs(math.sin(angle))
 dist=max(extent*2.06,e.z*3.65,e.y*2.05,e.x*2.27)*1.19
 if any(k in n for k in ("Fungal","Crawler","Centipede","Sorcerer","Gargoyle","Vesper","Boar","Spineback","Warden")):dist*=1.14
 if any(k in n for k in ("Dragon","Rootcoil","Python","Viper")):dist*=.95
 if any(k in n for k in ('Fungal','Warden','Centipede','Crawler')):dist*=.93
 if 'Demon' in n and 'Wolf' not in n:angle=.36
 lift=.047 if e.z>88 else .143
 if n.endswith(('V','VI')):
  if 'Dragon' in n or 'Constrictor' in n:angle=.84
  if 'Rootcoil' in n or 'Python' in n:angle=.86
  if 'Imp' in n or 'Skulker' in n:angle=.69
  if 'Warden' in n or 'Sorcerer' in n:dist*=.94
  lift+=.054
 take(n,(center.x+dist*math.sin(angle),center.y+dist*math.cos(angle),center.z+dist*lift),(center.x,center.y,center.z),51)
 if p.z>0:
  rad=max(52,min(365,e.z*1.52+e.x*.36))
  if any(k in n for k in ['Constrictor','Rootcoil','Viper','Python','Dragon']):rad=269 if 'Dragon' not in n else 405
  if "Centipede" in n:rad*=1.72
  if "Spider" in n:rad*=1.21
  if n.endswith(('WyrmVI','WyrmV','WyrmIV')) and ('Demon' in n or 'Chimera' in n):rad*=.67
  if n.endswith(('HauntVI','HauntV','HauntIV')):rad*=.82
  take(n+'_Face',(p.x+rad*.79,p.y+rad,p.z+rad*.18),(p.x,p.y+rad*.14,p.z-4),47)
 a.set_actor_location(V(0,0,-8000),False,True)



