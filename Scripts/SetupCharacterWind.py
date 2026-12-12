"""Configure continuous skeletal/weapon velocity injection and optional skill overrides.

Run after a full build: python Scripts/RunEditorPython.py Scripts/SetupCharacterWind.py
"""
import unreal

library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
root = '/Game/Combat/Wind'
assert not unreal.EditorLevelLibrary.get_pie_worlds(False), 'End PIE before configuring assets'


def data_asset(name, cls):
    asset = unreal.load_asset(root + '/' + name)
    if asset:
        assert isinstance(asset, cls)
        return asset, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    asset = tools.create_asset(name, root, cls, factory)
    assert asset
    return asset, True


default, created = data_asset('DA_CharacterMotionResponse', unreal.AscendWindMotorProfile)
if created:
    default.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
    default.set_editor_property('shape', unreal.AscendWindMotorShape.SPHERE)
    default.set_editor_property('radius', 180.0)
    default.set_editor_property('edge_falloff', .5)
    default.set_editor_property('motion_velocity_scale', 1.0)
    default.set_editor_property('motion_response', 12.0)
    assert library.save_loaded_asset(default, False)

slash, _ = data_asset('DA_WindSaberSlash', unreal.AscendWindMotorProfile)
heavy, _ = data_asset('DA_WindSaberHeavyBurst', unreal.AscendWindMotorProfile)
output, _ = data_asset('DA_PlayerWindOutput', unreal.AscendCharacterWindProfile)
saber = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert saber
if not output.get_editor_property('motion_sources'):
    # One-time migration from constant montage gusts to animated point sampling.
    source = unreal.AscendWindMotionSource()
    source.set_editor_property('bone', 'pelvis')
    source.set_editor_property('velocity_scale', .6)
    source.set_editor_property('radius_scale', 1.2)
    output.set_editor_property('motion_sources', [source])
    output.set_editor_property('default_motor', default)
    output.set_editor_property('strength_scale', 1.5)
    output.set_editor_property('minimum_speed', 60.0)
    for response, radius, velocity_scale, coupling in [(slash, 200.0, 1.5, 18.0), (heavy, 260.0, 2.0, 24.0)]:
        response.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
        response.set_editor_property('shape', unreal.AscendWindMotorShape.SPHERE)
        response.set_editor_property('radius', radius)
        response.set_editor_property('motion_velocity_scale', velocity_scale)
        response.set_editor_property('motion_response', coupling)
        assert library.save_loaded_asset(response, False)
    assert library.save_loaded_asset(output, False)

if abs(output.get_editor_property('maximum_sample_delta_time') - .1) < .001:
    output.set_editor_property('maximum_sample_delta_time', .25)
    assert library.save_loaded_asset(output, False)

bp = unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
assert bp
wind = unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.AscendCharacterWindComponent)
assert wind
if wind.get_editor_property('profile') != output:
    wind.set_editor_property('profile', output)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert library.save_loaded_asset(bp, False)

for chain, response in [('light_attacks', slash), ('heavy_attacks', heavy)]:
    for stage in saber.get_editor_property(chain):
        montage = stage.get_editor_property('montage')
        events = unreal.AnimationLibrary.get_animation_notify_events(montage)
        wind_states = [e.get_editor_property('notify_state_class') for e in events
                       if isinstance(e.get_editor_property('notify_state_class'), unreal.AscendWindOutputNotifyState)]
        if not wind_states:
            hit = next(e for e in events if e.get_editor_property('notify_state_class') and
                       e.get_editor_property('notify_state_class').get_class().get_name() == 'AscendMeleeWindow')
            start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(hit)
            duration = unreal.AnimationLibrary.get_anim_notify_event_duration(hit)
            track = unreal.AnimationLibrary.get_animation_notify_track_names(montage)[0]
            state = unreal.AnimationLibrary.add_animation_notify_state_event(
                montage, track, start, duration, unreal.AscendWindOutputNotifyState)
            state.set_editor_property('motor_profile', response)
        # Save old serialized visual overrides out of the updated notify class.
        assert library.save_loaded_asset(montage, False)
        print('CHARACTER_MOTION_WIND_OVERRIDE', montage.get_name(), response.get_name())
print('CHARACTER_MOTION_WIND_READY', len(output.get_editor_property('motion_sources')))
