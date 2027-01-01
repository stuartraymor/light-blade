"""Bind UV0 iris pigments to the Wild and Groom eye discs after skeletal mesh import."""
from pathlib import Path
import unreal as u

def bind_eyes():
    root='/Game/LightBlade/ArtExpansion'
    src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Textures/Irises'
    lib=u.EditorAssetLibrary
    edit=u.MaterialEditingLibrary
    tools=u.AssetToolsHelpers.get_asset_tools()
    matpath=root+'/Materials'
    texpath=root+'/Textures/Irises'
    families={'FenHowler':'Amber','FrostHowler':'Amber','CoalWhelp':'Ember',
              'OssuaryHound':'Glacier','Thornwidow':'Garnet'}
    def get(name,typ,factory):
        path=matpath+'/'+name
        return u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,matpath,typ,factory())
    def texture(pigment):
        name='T_Iris_'+pigment
        path=texpath+'/'+name
        if not lib.does_asset_exist(path):
            task=u.AssetImportTask()
            task.filename=str(src/(name+'.png'))
            task.destination_path=texpath
            task.automated=task.save=True
            tools.import_asset_tasks([task])
        tex=u.load_asset(path)
        if not tex:
            raise RuntimeError('Iris import failed for '+path)
        tex.set_editor_property('srgb',True)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
        lib.save_loaded_asset(tex,False)
        return tex
    maps={key:texture(key) for key in sorted(set(families.values()))}
    master=get('M_IrisPigment',u.Material,u.MaterialFactoryNew)
    edit.delete_all_material_expressions(master)
    def expr(kind,x,y,**props):
        obj=edit.create_material_expression(master,getattr(u,'MaterialExpression'+kind),x,y)
        for key,v in props.items():obj.set_editor_property(key,v)
        return obj
    def prop(n,p,out=''):
        assert edit.connect_material_property(n,out,getattr(u.MaterialProperty,'MP_'+p)),p
    uv=expr('TextureCoordinate',-1240,-20,coordinate_index=0)
    color=expr('TextureSampleParameter2D',-880,-20,parameter_name='IrisMap',texture=maps['Amber'],
               sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    assert edit.connect_material_expressions(uv,'',color,'UVs')
    prop(color,'BASE_COLOR','RGB')
    radiance=expr('Multiply',-390,244,const_b=.24)
    assert edit.connect_material_expressions(color,'RGB',radiance,'A')
    prop(radiance,'EMISSIVE_COLOR')
    prop(expr('Constant',-390,-120,r=.21),'SPECULAR')
    prop(expr('Constant',-390,50,r=.37),'ROUGHNESS')
    master.set_editor_property('two_sided',True)
    edit.set_material_usage(master,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    edit.recompile_material(master)
    lib.save_loaded_asset(master,False)
    instances={}
    for key,tex in maps.items():
        mi=get('MI_Iris_'+key,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
        edit.set_material_instance_parent(mi,master)
        edit.set_material_instance_texture_parameter_value(mi,'IrisMap',tex)
        edit.update_material_instance(mi)
        lib.save_loaded_asset(mi,False)
        instances[key]=mi
    # Unreal's SkeletalMaterial array returned by get_editor_property can be a copy.
    # Bind the local instance already referenced by each mesh instead. Do not edit
    # Interchange's shared default materials or touch other ArtExpansion families.
    for collection in ('Wild','Groom'):
        folder=root+'/Creatures/'+collection
        if not lib.does_directory_exist(folder):
            continue
        for path in lib.list_assets(folder):
            if '/Materials/' not in path:
                continue
            asset_name=path.split('/Materials/')[-1].split('.')[0]
            if not asset_name.lower().endswith('_glow'):
                continue
            key=next((value for family,value in families.items() if family in path),None)
            if not key:
                continue
            local=u.load_asset(path)
            if not isinstance(local,u.MaterialInstanceConstant):
                raise RuntimeError('Unexpected glTF eye material type '+path)
            edit.set_material_instance_parent(local,instances[key])
            edit.set_material_instance_texture_parameter_value(local,'IrisMap',maps[key])
            edit.update_material_instance(local)
            if not lib.save_loaded_asset(local,False):
                raise RuntimeError('Iris instance was not saved '+path)
            bound=local.get_editor_property('parent')
            assert bound.get_path_name()==instances[key].get_path_name(),path
            u.log('IRIS_DIRECT '+path+' -> '+bound.get_name())
bind_eyes()
