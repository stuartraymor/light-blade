from pathlib import Path
exec(Path(__file__).with_name('finish_art.py').read_text(encoding='utf-8-sig').split('materials={')[0])
dest=root+'/Forest/Gloaming/Gloaming'
mi={n:foliage(n,dest+'/Textures/'+n) for n in ('WF_DuskSpray','WF_VaultSpray')}
for p in lib.list_assets(dest+'/StaticMeshes'):
 a=u.load_asset(p)
 for i,s in enumerate(a.get_editor_property('static_materials')):
  k=str(s.material_slot_name)
  if k in mi:
   a.set_material(i,mi[k]);lib.save_loaded_asset(a);u.log('ART_WIND '+a.get_name())
