"""blender -b -P build_props.py -- <cc0 dir> <out dir> : decimates Poly Haven (CC0) props to game budgets"""
import bpy, sys, os, glob
cc,out=sys.argv[sys.argv.index('--')+1:][:2]
J=[('polyhaven-models-nature/fern_02',6000),('polyhaven-models-nature/boulder_01',4000),('polyhaven-models-nature/dead_tree_trunk',5000),('polyhaven-models-nature/dead_tree_trunk_02',4500),('polyhaven-models-nature/dandelion_01',5000),
('polyhaven-models-nature-3/nettle_plant',7000),('polyhaven-models-nature-5/rock_moss_set_01',9000),('polyhaven-models-nature-5/rock_moss_set_02',9000),('polyhaven-models-nature-5/root_cluster_01',7000),('polyhaven-models-nature-5/tree_stump_01',4000),('polyhaven-models-nature-5/shrub_03',8000),('polyhaven-models-nature-5/weed_plant_02',9000),
('polyhaven-models-weapons/kite_shield',3000),('polyhaven-models-lighting/wooden_lantern_01',3500),('polyhaven-models-architecture/stone_fire_pit',3900),('polyhaven-models-architecture/large_castle_door',5000),
('polyhaven-models-containers-and-storage/Barrel_01',2700),('polyhaven-models-containers-and-storage/wooden_crate_01',2500),('polyhaven-models-containers-and-storage/wooden_crate_02',2500),('polyhaven-models-containers-and-storage/wooden_bucket_01',2500),('polyhaven-models-containers-and-storage/wicker_basket_01',3500),('polyhaven-models-containers-and-storage/wooden_barrels_01',9000)]
for p,b in J:
    n=os.path.basename(p); bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=glob.glob(f'{cc}/{p}/1k/*.gltf')[0])
    ob=[o for o in bpy.data.objects if o.type=='MESH']; tot=sum(sum(len(q.vertices)-2 for q in o.data.polygons) for o in ob)
    for o in ob:
        if tot>b: m=o.modifiers.new('d','DECIMATE'); m.ratio=b/tot
    for m in bpy.data.materials: m.name=n+'__'+m.name
    dims=[(o.name,[round(x,2) for x in o.dimensions]) for o in ob][:7]
    bpy.ops.export_scene.gltf(filepath=f'{out}/{n}.glb',export_apply=True,export_image_format='AUTO',export_tangents=False)
    print('PROP',n,tot,'->',b,dims)
