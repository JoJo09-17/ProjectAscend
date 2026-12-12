"""Remove the legacy Fire recipe mapping for the unequipped element."""
import unreal
path='/Game/Combat/FX/Saber/Light/DA_SaberFX_Light_Set'
fxset=unreal.load_asset(path)
assert fxset
mapping=dict(fxset.get_editor_property('elements'))
default=fxset.get_editor_property('default_profile')
fire=mapping.get(unreal.AscendElement.FIRE)
assert default and default!=fire
if mapping.get(unreal.AscendElement.NONE)==fire:
    fxset.modify()
    mapping[unreal.AscendElement.NONE]=default
    fxset.set_editor_property('elements',mapping)
    assert unreal.EditorAssetLibrary.save_loaded_asset(fxset,False)
assert fxset.get_editor_property('elements')[unreal.AscendElement.NONE]!=fire
assert fxset.get_editor_property('elements')[unreal.AscendElement.FIRE]==fire
print('NONE_FX',default.get_path_name(),'CUES',len(default.get_editor_property('cues')))
unreal.EditorAssetLibrary.sync_browser_to_objects([path])
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([fxset])
