"""Keep the authored complexion maps under direct light without additive red scatter."""
import unreal as u
p='/Game/LightBlade/ArtExpansion/Materials/Close/M_Complexion'
m=u.load_asset(p)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_DEFAULT_LIT)
u.MaterialEditingLibrary.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m,False)
u.log('SKIN_BALANCE '+str(m.get_editor_property('shading_model')))
