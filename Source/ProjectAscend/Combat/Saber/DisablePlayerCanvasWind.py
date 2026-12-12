"""Keep player flame independent of wind; leave wind emitters and other canvases intact."""
import unreal

level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(), 'End PIE before changing blueprint defaults'
bp = unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
assert bp
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
canvases = []
for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
    data = subsystem.k2_find_subobject_data_from_handle(handle)
    obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)
    if isinstance(obj, unreal.FluidNinjaCppComponent):
        canvases.append(obj)
assert len(canvases) == 1, str(canvases)
canvas = canvases[0]
canvas.set_editor_property('bReceiveWindMotors', False)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
assert not canvas.get_editor_property('bReceiveWindMotors')
default = unreal.get_default_object(unreal.FluidNinjaCppComponent.static_class())
assert default.get_editor_property('bReceiveWindMotors'), 'Global wind reception must remain enabled'
print('PLAYER_CANVAS_WIND_DISABLED', canvas.get_path_name(), 'GLOBAL_WIND_ENABLED')
