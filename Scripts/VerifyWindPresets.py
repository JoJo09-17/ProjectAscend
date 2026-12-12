"""Verify saved wind presets and their placeable Blueprint wiring in the editor."""
import unreal

root = '/Game/Combat/Wind'
expected = {
    'BP_WindBreeze': ('DA_WindBreeze', 'NS_WindSwirlDust', True),
    'BP_WindJet': ('DA_WindJet', 'NS_WindJet', True),
    'BP_WindVortex': ('DA_WindVortex', 'NS_WindSwirlDust', True),
    'BP_WindBlocker': ('DA_WindBlocker', None, True),
    'BP_WindBurst': ('DA_WindBurst', 'NS_WindBurst', False),
}
for name, (profile_name, fx_name, active) in expected.items():
    bp = unreal.load_asset(root + '/Actors/' + name)
    assert isinstance(bp, unreal.Blueprint), name
    actor = unreal.get_default_object(bp.generated_class())
    motor = actor.get_editor_property('motor')
    profile = motor.get_editor_property('profile')
    assert profile and profile.get_name() == profile_name, (name, profile)
    assert bool(motor.get_editor_property('enabled')) == active, name
    if name == 'BP_WindVortex':
        assert abs(motor.get_editor_property('relative_rotation').pitch - 90) < .1
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    effects = []
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
        data = subsystem.k2_find_subobject_data_from_handle(handle)
        component = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
        if isinstance(component, unreal.NiagaraComponent):
            effects.append(component)
    assert len(effects) == (1 if fx_name else 0), (name, effects)
    if effects:
        system = effects[0].get_editor_property('asset')
        assert system and system.get_name() == fx_name, (name, system)
        assert bool(effects[0].get_editor_property('auto_activate')) == active, name
        assert unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system) > 0
        if name in ('BP_WindBreeze', 'BP_WindVortex'):
            expected_rate = 10.0 if name == 'BP_WindBreeze' else 40.0
            actual_rate = effects[0].get_variable_float('User.SpawnRate')
            print('WIND_SPAWN_RATE', name, actual_rate)
            if isinstance(actual_rate, tuple):
                actual_rate = actual_rate[0]
            assert abs(actual_rate - expected_rate) < .001, (name, actual_rate)
        if name == 'BP_WindVortex':
            assert abs(effects[0].get_editor_property('relative_rotation').pitch + 90) < .1
    print('WIND_PRESET_VERIFIED', name, profile_name, fx_name, 'auto', active)
print('WIND_PRESETS_VERIFIED')

# Spawn a temporary rig so inherited C++ component defaults and registration are
# checked on real actor instances, not only on Blueprint templates.
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
temporary = []
base = unreal.Vector(80000, 80000, 1500)
try:
    field = editor.spawn_actor_from_class(unreal.AscendWindFieldActor, base)
    assert field
    temporary.append(field)
    field_component = field.get_editor_property('field')
    field_component.set_editor_property('bUseManualCenter', True)
    field_component.set_editor_property('ManualCenter', base)
    for index, name in enumerate(expected):
        bp = unreal.load_asset(root + '/Actors/' + name)
        instance = editor.spawn_actor_from_class(bp.generated_class(),
                                                 base + unreal.Vector(index * 150, 0, 0))
        assert instance, name
        temporary.append(instance)
        motor = instance.get_editor_property('motor')
        assert motor.get_editor_property('profile').get_name() == expected[name][0], name
        visual = instance.get_component_by_class(unreal.NiagaraComponent)
        expected_visual = expected[name][1]
        assert bool(visual) == bool(expected_visual), (name, visual)
        if visual:
            assert visual.get_editor_property('asset').get_name() == expected_visual, name
        print('WIND_PRESET_SPAWNED', name, 'active', motor.get_editor_property('enabled'))
    field_component.update_field_once(.016)
    assert field_component.get_last_motor_count() == 4, field_component.get_last_motor_count()
    print('WIND_PRESET_RUNTIME_REGISTERED', field_component.get_last_motor_count())
finally:
    editor.destroy_actors(temporary)
print('WIND_PRESETS_RUNTIME_VERIFIED')
