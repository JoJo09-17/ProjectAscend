"""Check complete Night fidelity, editor switching, invalid indices and saved defaults."""
import json
from pathlib import Path
import math
import unreal

FIELDS = {'DirectionalLightComponent': 'directional_light', 'SkyLightComponent': 'sky_light',
          'ExponentialHeightFogComponent': 'height_fog', 'PostProcessComponent': 'post_process'}
SKIP = {'absolute_location', 'absolute_rotation', 'absolute_scale', 'asset_user_data',
        'asset_user_data_editor_only', 'auto_activate', 'can_ever_affect_navigation',
        'component_tags', 'detail_mode', 'editable_when_inherited', 'is_editor_only',
        'mobility', 'primary_component_tick', 'replicate_using_registered_sub_object_list',
        'replicates', 'should_update_physics_volume', 'use_attach_parent_bound'}

def matching_snapshot(value, schema):
    if isinstance(schema, dict):
        if 'enum' in schema:
            return dict(schema, value=value.value)
        if 'asset' in schema:
            return {'asset': value.get_path_name()}
        return {'struct': schema['struct'], 'properties': {
            name: matching_snapshot(value.get_editor_property(name), item)
            for name, item in schema['properties'].items()}}
    if isinstance(schema, list):
        assert len(value) == len(schema)
        return [matching_snapshot(v, s) for v, s in zip(value, schema)]
    return value

def compare(actual, expected, path):
    if isinstance(expected, dict):
        if 'enum' in expected:
            assert actual.value == expected['value'], path
        elif 'asset' in expected:
            assert actual.get_path_name() == expected['asset'], path
        else:
            for name, value in expected['properties'].items():
                compare(actual.get_editor_property(name), value, path + '.' + name)
    elif isinstance(expected, list):
        assert len(actual) == len(expected), path
        for i, value in enumerate(expected):
            compare(actual[i], value, path + '.' + str(i))
    elif isinstance(expected, float):
        assert math.isclose(actual, expected, rel_tol=1e-5, abs_tol=1e-5), (path, actual, expected)
    else:
        assert actual == expected, (path, actual, expected)

snapshot = json.loads(Path(__file__).with_name('DevelopmentNightLighting.json').read_text(encoding='utf-8'))
for row in snapshot:
    if row['class'] == 'SkyLightComponent':
        row['properties']['cast_shadows'] = False  # Intentional shared DFAO fix.
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
actor = next(a for a in actors if isinstance(a, unreal.AscendLevelVisuals))
assert len(actor.da_list) == 2
assert actor.time_index == 0
assert actor.da_list[0].get_name() == 'DA_Lighting_Night'
assert actor.da_list[1].get_name() == 'DA_Lighting_Day'
checked = 0
for index in [0, 1, 0, 1, 0]:
    assert actor.set_time_index(index)
    assert actor.time_index == index
    for row in snapshot:
        cls = getattr(unreal, row['class'])
        component = actor.get_component_by_class(cls)
        preset_component = actor.da_list[index].get_editor_property(FIELDS[row['class']])
        for name, original in row['properties'].items():
            if name in SKIP:
                continue
            # For Day compare against the DA; for Night compare every captured value.
            if index == 0:
                compare(component.get_editor_property(name), original, row['class'] + '.' + name)
                compare(preset_component.get_editor_property(name), original, 'NightDA.' + name)
            else:
                expected = matching_snapshot(preset_component.get_editor_property(name), original)
                compare(component.get_editor_property(name), expected, 'Day.' + name)
            checked += 1
assert not actor.set_time_index(-1)
assert not actor.set_time_index(2)
assert actor.time_index == 0
saved_list = list(actor.da_list)
actor.set_editor_property('da_list', [saved_list[0], None])
assert not actor.set_time_index(1)
assert actor.time_index == 0
actor.set_editor_property('da_list', saved_list)
assert actor.set_time_index(0)
bp = unreal.load_asset('/Game/LevelPrototyping/Blueprints/LevelVisuals')
cdo = unreal.get_default_object(bp.generated_class())
assert cdo.time_index == 0 and list(cdo.da_list) == saved_list
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
print('LIGHTING_PRESETS_VERIFIED', checked, 'component property comparisons; Night restored')
