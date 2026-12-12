"""Keep foliage material combustion, with scene Ninja generation and spread disabled."""
import unreal
profile = unreal.load_asset('/Game/Environment/DA_Environment')
assert profile
profile.set_editor_property('bEnableNinjaPresentation', False)
profile.set_editor_property('bEnableFireSpread', False)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, False)
print('MATERIAL_ONLY_COMBUSTION_READY', profile.get_path_name())
