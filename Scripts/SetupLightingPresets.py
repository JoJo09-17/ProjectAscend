"""Create Night/Day lighting DAs and connect them to the existing LevelVisuals BP."""
from pathlib import Path
import json
import unreal

ROOT = '/Game/LevelPrototyping/Blueprints'
FIELDS = {'DirectionalLightComponent': 'directional_light', 'SkyLightComponent': 'sky_light',
          'ExponentialHeightFogComponent': 'height_fog', 'PostProcessComponent': 'post_process'}
# Component infrastructure is owned by LevelVisuals; it is not a time-of-day setting.
SKIP = {'absolute_location', 'absolute_rotation', 'absolute_scale', 'asset_user_data',
        'asset_user_data_editor_only', 'auto_activate', 'can_ever_affect_navigation',
        'component_tags', 'detail_mode', 'editable_when_inherited', 'is_editor_only',
        'mobility', 'primary_component_tick', 'replicate_using_registered_sub_object_list',
        'replicates', 'should_update_physics_volume', 'use_attach_parent_bound'}

def decode(value):
    if isinstance(value, list):
        return [decode(item) for item in value]
    if not isinstance(value, dict):
        return value
    if 'enum' in value:
        enum = getattr(unreal, value['enum'])
        return next(getattr(enum, name) for name in dir(enum)
                    if isinstance(getattr(enum, name), enum) and getattr(enum, name).value == value['value'])
    if 'asset' in value:
        asset = unreal.load_object(None, value['asset'])
        assert asset, value['asset']
        return asset
    struct = getattr(unreal, value['struct'])()
    for name, item in value['properties'].items():
        struct.set_editor_property(name, decode(item))
    return struct

def create_preset(name):
    path = ROOT + '/' + name
    existing = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if existing:
        assert isinstance(existing, unreal.AscendLightingPreset)
        return existing
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendLightingPreset)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.AscendLightingPreset, factory)

def main():
    snapshot = json.loads(Path(__file__).with_name('DevelopmentNightLighting.json').read_text(encoding='utf-8'))
    night = create_preset('DA_Lighting_Night')
    day = create_preset('DA_Lighting_Day')
    for preset, label in [(night, 'Night'), (day, 'Day')]:
        preset.set_editor_property('display_name', label)
        for row in snapshot:
            target = preset.get_editor_property(FIELDS[row['class']])
            for name, value in row['properties'].items():
                if name not in SKIP:
                    target.set_editor_property(name, decode(value))
        # SkyLight's shadow switch controls DFAO. Its hard self-occlusion breaks
        # the painted rock shading; keep direct sunlight shadows independently.
        preset.get_editor_property('sky_light').set_editor_property('cast_shadows', False)
    sun = day.get_editor_property('directional_light')
    sun.set_editor_property('intensity', 5.0)
    sun.set_editor_property('light_color', unreal.Color(r=255, g=244, b=224, a=255))
    sun.set_editor_property('relative_rotation', unreal.Rotator(pitch=-55, yaw=-35, roll=0))
    sky = day.get_editor_property('sky_light')
    sky.set_editor_property('intensity', 1.0)
    sky.set_editor_property('light_color', unreal.Color(r=220, g=237, b=255, a=255))
    fog = day.get_editor_property('height_fog')
    fog.set_editor_property('fog_density', 0.025)
    fog.set_editor_property('fog_height_falloff', 0.2)
    fog.set_editor_property('fog_inscattering_luminance', unreal.LinearColor(r=0.65, g=0.78, b=1.0, a=1.0))
    post = day.get_editor_property('post_process')
    settings = post.get_editor_property('settings')
    settings.set_editor_property('auto_exposure_bias', -0.3)
    settings.set_editor_property('override_lumen_final_gather_quality', True)
    settings.set_editor_property('lumen_final_gather_quality', 4.0)
    post.set_editor_property('settings', settings)
    for preset in [night, day]:
        assert unreal.EditorAssetLibrary.save_loaded_asset(preset, only_if_is_dirty=False)

    bp = unreal.load_asset(ROOT + '/LevelVisuals')
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, unreal.AscendLevelVisuals)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('da_list', [night, day])
    cdo.set_editor_property('time_index', 0)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world.get_path_name().split('.')[0] != '/Game/Maps/DevelopmentMap':
        assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        assert unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/DevelopmentMap')
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    visuals = [actor for actor in actors if isinstance(actor, unreal.AscendLevelVisuals)]
    assert visuals, 'DevelopmentMap must contain LevelVisuals'
    for actor in visuals:
        actor.set_editor_property('da_list', [night, day])
        actor.set_editor_property('time_index', 0)
        assert actor.apply_lighting()
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    print('LIGHTING_PRESETS_SETUP_COMPLETE', [(a.get_actor_label(), a.time_index) for a in visuals])

main()
