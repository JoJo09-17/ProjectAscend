"""Keep the vortex motor axis upright without tilting its Niagara visual."""
import unreal

blueprint = unreal.load_asset('/Game/Combat/Wind/Actors/BP_WindVortex')
assert blueprint, 'BP_WindVortex is missing'
default = unreal.get_default_object(blueprint.generated_class())
motor = default.get_editor_property('motor')
assert motor, 'Vortex motor is missing'
motor.set_editor_property('relative_rotation', unreal.Rotator(pitch=90, yaw=0, roll=0))

subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
visuals = []
for handle in subobjects.k2_gather_subobject_data_for_blueprint(blueprint):
    data = subobjects.k2_find_subobject_data_from_handle(handle)
    component = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
    if isinstance(component, unreal.NiagaraComponent):
        component.set_editor_property('relative_rotation', unreal.Rotator(pitch=-90, yaw=0, roll=0))
        visuals.append(component)
assert len(visuals) == 1, ('Expected one Niagara visual', visuals)
unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint)
print('WIND_VORTEX_ORIENTED', motor.get_editor_property('relative_rotation'),
      visuals[0].get_editor_property('relative_rotation'))
