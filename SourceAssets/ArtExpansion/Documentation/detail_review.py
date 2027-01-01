"""Use in an isolated render commandlet. Two angles per featured subject."""
import os
from pathlib import Path
base=Path(__file__).resolve().parent
scene=(base/'portraits.py').read_text(encoding='utf-8-sig').split('def frame(n):')[0]
if os.environ.get('ART_SET') in ('Hunt','Dread','Fangs'):
 scene=scene.replace('range(38)','range(8)').replace('U(517,997)','U(794,997)').replace('U(-965,-264)','U(-1290,-1050)').replace('255,231,204','211,222,255').replace('147,181,224','118,147,207').replace('158,208,255','157,204,246')
exec(scene)
# Add a broad warm key and cold edge for the facial study.
key=spawn(u.PointLight,(89,166,220))
lc=key.get_editor_property('light_component')
lc.set_editor_property('intensity',2.3)
lc.set_editor_property('light_color',u.Color(255,220,188,255))
lc.set_editor_property('attenuation_radius',520.)
lc.set_editor_property('source_radius',24.)
lc.set_editor_property('cast_shadows',False)
def detail(n):
 a=model(n,0,0,0,0)
 center,e=a.get_actor_bounds(False)
 pose(a,n)
 sc=a.skeletal_mesh_component
 u.AutomationLibrary.finish_loading_before_screenshot()
 if 'Tailored' in n or 'Close' in n:
  try:
   mesh=u.load_asset(paths[n])
   u.log('FACE_CURVES '+n+' '+str([str(t.get_name()) for t in mesh.get_editor_property('morph_targets')]))
  except Exception as e:u.log('MORPH_CHECK '+str(e)+' '+str([k for k in dir(mesh) if 'morph' in k]))
 p=sc.get_socket_location('head')
 u.log('HEAD '+n+' '+str(p))
 monster=n.startswith('SK_')
 angle=.29 if monster else -.26
 if n in ('SK_OssuaryHound','SK_Thornwidow','SK_CoalWhelp'):angle=.84
 dist=max(e.x*2.5,e.y*2.41,e.z*3.94)*1.16
 take(n,(dist*math.sin(angle),dist*math.cos(angle),center.z-dist*.079 if monster else center.z+dist*.082),(center.x,center.y,center.z),50)
 if not monster:
  z=max(135,min(193,p.z+5))
  take(n+'_Face',(p.x+38,p.y+119,z+4),(p.x,p.y,z-7),38)
  if 'Kaelen' in n:
   a.set_actor_rotation(R(yaw=180),False)
   take(n+'_Gear',(-98,235,129),(0,0,122),45)
 else:
  rad=max(112,min(e.z*1.55,253))
  if n=='SK_Thornwidow':rad=190
  if n=='SK_CoalWhelp':rad=103
  take(n+'_Face',(p.x+rad*.52,p.y+rad,p.z+rad*.116),(p.x,p.y+12,p.z-5),48)
 a.set_actor_location(V(0,0,-5000),False,True)
for n in os.environ['ART_NAMES'].split(','):
 if n in paths:detail(n)
 else:u.log_error('Missing '+n)




