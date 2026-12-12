"""Author reusable AscendWind motor, Niagara and placeable Blueprint presets.

Run with: python Scripts/RunEditorPython.py Scripts/SetupWindPresets.py
Existing named assets are updated in place; third-party source systems are read only.
"""
import unreal

ROOT = '/Game/Combat/Wind'
MOTORS = ROOT + '/Motors'
FX = ROOT + '/FX'
ACTORS = ROOT + '/Actors'
library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)


def save(asset):
    assert library.save_loaded_asset(asset, only_if_is_dirty=False), asset.get_path_name()


def asset(name, folder, cls, factory):
    path = folder + '/' + name
    existing = unreal.load_asset(path)
    if existing:
        assert isinstance(existing, cls), (path, existing.get_class().get_name())
        return existing
    created = tools.create_asset(name, folder, cls, factory)
    assert created, path
    return created


def profile(name, motor_type, shape, radius, box, strength, falloff, attachment_velocity=False):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendWindMotorProfile)
    result = asset(name, MOTORS, unreal.AscendWindMotorProfile, factory)
    result.set_editor_property('motor_type', motor_type)
    result.set_editor_property('shape', shape)
    result.set_editor_property('radius', radius)
    result.set_editor_property('box_extent', unreal.Vector(*box))
    result.set_editor_property('strength', strength)
    result.set_editor_property('edge_falloff', falloff)
    result.set_editor_property('add_attachment_velocity', attachment_velocity)
    result.set_editor_property('attachment_velocity_scale', 1.0)
    save(result)
    print('WIND_MOTOR_PRESET', result.get_path_name(), motor_type, shape, strength)
    return result


def niagara(name, source):
    path = FX + '/' + name
    result = unreal.load_asset(path)
    if not result:
        result = library.duplicate_asset(source, path)
    assert isinstance(result, unreal.NiagaraSystem), path
    assert unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(result) > 0, path
    save(result)
    print('WIND_NIAGARA_PRESET', result.get_path_name(), 'emitters',
          unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(result))
    return result


def component_templates(blueprint):
    for handle in subobjects.k2_gather_subobject_data_for_blueprint(blueprint):
        data = subobjects.k2_find_subobject_data_from_handle(handle)
        component = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
        yield handle, component


def actor(name, motor_profile, visual=None, auto_activate=True, visual_settings=None):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.AscendWindMotorActor)
    bp = asset(name, ACTORS, unreal.Blueprint, factory)
    default = unreal.get_default_object(bp.generated_class())
    motor = default.get_editor_property('motor')
    assert isinstance(motor, unreal.AscendWindMotorComponent), name
    motor.set_editor_property('profile', motor_profile)
    motor.set_editor_property('enabled', auto_activate)
    if name == 'BP_WindVortex':
        # The stock sandstorm visual is upright. Rotate only the motor axis to
        # world Z so a freshly placed vortex swirls across horizontal canvases.
        motor.set_editor_property('relative_rotation', unreal.Rotator(pitch=90, yaw=0, roll=0))
    if visual:
        handles = list(component_templates(bp))
        niagara = next((obj for _, obj in handles if isinstance(obj, unreal.NiagaraComponent)), None)
        if niagara is None:
            parent = next((handle for handle, obj in handles
                           if isinstance(obj, unreal.AscendWindMotorComponent)), None)
            assert parent, ('No motor handle', name, [(str(h), str(o)) for h, o in handles])
            params = unreal.AddNewSubobjectParams(parent_handle=parent,
                                                  new_class=unreal.NiagaraComponent,
                                                  blueprint_context=bp)
            handle, failure = subobjects.add_new_subobject(params)
            niagara = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(
                subobjects.k2_find_subobject_data_from_handle(handle))
            assert isinstance(niagara, unreal.NiagaraComponent), (name, str(failure))
        niagara.set_editor_property('asset', visual)
        niagara.set_editor_property('auto_activate', auto_activate)
        if name == 'BP_WindVortex':
            niagara.set_editor_property('relative_rotation', unreal.Rotator(pitch=-90, yaw=0, roll=0))
        for parameter, value in (visual_settings or {}).items():
            if isinstance(value, tuple):
                niagara.set_variable_vec3(parameter, unreal.Vector(*value))
            else:
                niagara.set_variable_float(parameter, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
    print('WIND_ACTOR_PRESET', bp.get_path_name(), motor_profile.get_name(),
          visual.get_name() if visual else 'no visual')
    return bp


directional = unreal.AscendWindMotorType.DIRECTIONAL
omni = unreal.AscendWindMotorType.OMNI
vortex = unreal.AscendWindMotorType.VORTEX
blocker = unreal.AscendWindMotorType.BLOCKER
sphere = unreal.AscendWindMotorShape.SPHERE
box = unreal.AscendWindMotorShape.BOX

breeze = profile('DA_WindBreeze', directional, sphere, 900, (900, 900, 900), 260, .35)
jet = profile('DA_WindJet', directional, box, 900, (900, 220, 220), 1050, .2, True)
burst = profile('DA_WindBurst', omni, sphere, 520, (520, 520, 520), 1300, .4)
swirl = profile('DA_WindVortex', vortex, sphere, 650, (650, 650, 650), 850, .3)
wall = profile('DA_WindBlocker', blocker, box, 400, (400, 90, 350), 0, .1)

shot_base = '/Game/StylizedToonShotFX04/Particles/Niagara/'
jet_fx = niagara('NS_WindJet', shot_base + 'NS_ky_shotWind1')
burst_fx = niagara('NS_WindBurst', shot_base + 'NS_ky_hitWind1')
swirl_fx = niagara('NS_WindSwirlDust',
                   '/Game/FluidNinjaLive/UseCases/018_SnowAndSand/Niagara/NS_NonFluidDriven_SandStorm')

actor('BP_WindBreeze', breeze, swirl_fx, visual_settings={
    'User.SpawnRate': 10.0,
    'User.CurlNoiseStrength': 15.0,
    'User.ParticleVelocity': (70.0, 0.0, 0.0),
})
actor('BP_WindJet', jet, jet_fx)
actor('BP_WindVortex', swirl, swirl_fx, visual_settings={
    'User.SpawnRate': 40.0,
    'User.CurlNoiseStrength': 90.0,
    'User.ParticleVelocity': (0.0, 0.0, 110.0),
})
actor('BP_WindBlocker', wall)
# The burst is event driven: gameplay activates the motor and NS_WindBurst together.
actor('BP_WindBurst', burst, burst_fx, False)

print('WIND_PRESETS_READY')
