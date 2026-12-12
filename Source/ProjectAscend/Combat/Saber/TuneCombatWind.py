"""Gate player motion wind to combat and tune the character's actual fire preset."""
import unreal

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp = unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
wind = unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.AscendCharacterWindComponent)
assert wind and wind.profile
profile = wind.profile
profile.set_editor_property('combat_only', True)
profile.set_editor_property('velocity_smoothing_rate', 8.)
profile.set_editor_property('velocity_release_rate', 6.)
profile.set_editor_property('minimum_speed_blend_range', 60.)
elements = unreal.load_asset('/Game/Combat/Elements/DA_Elements')
fire = elements.canvas_styles[unreal.AscendElement.FIRE].preset
assert fire
# Previously 0.648: smaller trace footprints, still sourced entirely from Ninja DA.
fire.set_editor_property('brush_size', .24)
for asset in (profile, fire):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
print('COMBAT_WIND_TUNED', profile.get_path_name(), fire.get_path_name(), fire.brush_size)
