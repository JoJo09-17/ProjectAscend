"""Use the existing LevelVisuals/lighting DAs in the owned Composition test map.

Run in Unreal through RunEditorPython.py, or import and call setup_lighting().
inspect_loaded_previews() is read-only and also inspects other loaded preview worlds.
Neither entry point changes maps, edits a DA, nor regenerates the shared presets.
"""
import json
import math
from pathlib import Path
import unreal

MAP = '/Game/Developers/Composition/Maps/L_Composition'
OWNER = 'AscendComposition_v1'
LABEL = 'Composition_LevelVisuals'
BLUEPRINT = '/Game/LevelPrototyping/Blueprints/LevelVisuals'
PREVIEW_TAG = 'AscendCompositionPreviewLighting'
FIELDS = {'DirectionalLightComponent': 'directional_light', 'SkyLightComponent': 'sky_light',
          'ExponentialHeightFogComponent': 'height_fog', 'PostProcessComponent': 'post_process'}
# Same infrastructure exclusions as AscendLevelVisuals::CopyLightingProperties.
SKIP = {'absolute_location', 'absolute_rotation', 'absolute_scale', 'asset_user_data',
        'asset_user_data_editor_only', 'auto_activate', 'can_ever_affect_navigation',
        'component_tags', 'detail_mode', 'editable_when_inherited', 'is_editor_only',
        'mobility', 'primary_component_tick', 'replicate_using_registered_sub_object_list',
        'replicates', 'should_update_physics_volume', 'use_attach_parent_bound'}


def _schema():
    # This is a property-name inventory only. Expected VALUES always come from the live DA.
    path = Path(unreal.Paths.project_dir()) / 'Scripts/DevelopmentNightLighting.json'
    return json.loads(path.read_text(encoding='utf-8'))


def _encode(value):
    if value is None or isinstance(value, (bool, int, float, str)):
        return value
    if isinstance(value, unreal.Object):
        return {'asset': value.get_path_name()}
    for cls, fields in ((unreal.Rotator, ('pitch', 'yaw', 'roll')),
                        (unreal.Vector, ('x', 'y', 'z')),
                        (unreal.LinearColor, ('r', 'g', 'b', 'a')),
                        (unreal.Color, ('r', 'g', 'b', 'a'))):
        if isinstance(value, cls):
            return {name: getattr(value, name) for name in fields}
    if hasattr(value, 'export_text'):
        # Includes the ENTIRE post-process struct, override flags and any added blendables.
        # Struct.__str__ contains native addresses and is deliberately never compared.
        return {'struct': type(value).__name__, 'value': value.export_text()}
    if hasattr(value, 'value'):
        return {'enum': type(value).__name__, 'value': value.value}
    return [_encode(item) for item in value]


def _component_values(component, row):
    return {name: _encode(component.get_editor_property(name))
            for name in row['properties'] if name not in SKIP}


def _preset_values(preset):
    return {row['class']: _component_values(preset.get_editor_property(FIELDS[row['class']]), row)
            for row in _schema()}


def _compare(actual, expected, path):
    if isinstance(expected, dict):
        assert actual.keys() == expected.keys(), path
        for key in expected:
            _compare(actual[key], expected[key], path + '.' + key)
    elif isinstance(expected, list):
        assert len(actual) == len(expected), path
        for index, value in enumerate(expected):
            _compare(actual[index], value, path + '[' + str(index) + ']')
    elif isinstance(expected, float):
        assert math.isclose(actual, expected, rel_tol=1e-5, abs_tol=1e-5), (path, actual, expected)
    else:
        assert actual == expected, (path, actual, expected)


def _binding(target):
    presets = list(target.get_editor_property('da_list'))
    index = target.get_editor_property('time_index')
    assert 0 <= index < len(presets) and presets[index], 'Invalid LevelVisuals active DA: ' + target.get_path_name()
    return presets, index


def _binding_report(target):
    presets, index = _binding(target)
    return {'presets': [item.get_path_name() if item else None for item in presets],
            'time_index': index, 'active_preset': presets[index].get_path_name()}


def _check_actor(actor):
    presets, index = _binding(actor)
    expected = _preset_values(presets[index])
    actual = {}
    for row in _schema():
        components = list(actor.get_components_by_class(getattr(unreal, row['class'])))
        assert len(components) == 1, (actor.get_path_name(), row['class'], len(components))
        actual[row['class']] = _component_values(components[0], row)
    _compare(actual, expected, actor.get_path_name())
    return dict(_binding_report(actor), actor=actor.get_path_name(), components=actual,
                component_properties_matched=sum(len(values) for values in actual.values()))


def inspect_loaded_previews():
    """Inspect every non-level LevelVisuals instance without spawning or applying anything.

    UE's native ObjectIterator and Object.get_world expose actual transient actors.
    UWorld.WorldType is not reflected; the C++ viewport test verifies EditorPreview.
    The tag identifies this tool's previews without guessing from transient object names.
    """
    current = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    rows = []
    for actor in unreal.ObjectIterator(unreal.AscendLevelVisuals):
        world = actor.get_world()
        if not world or world == current:
            continue
        row = {'actor': actor.get_path_name(), 'world': world.get_path_name(),
               'composition_preview': actor.actor_has_tag(PREVIEW_TAG)}
        try:
            row.update(_check_actor(actor))
            row['passed'] = True
        except Exception as error:
            row['passed'] = False
            row['error'] = str(error)
        rows.append(row)
    return {'actors': rows, 'passed': all(row['passed'] for row in rows),
            'composition_preview_count': sum(row['composition_preview'] for row in rows),
            'world_type_validation': 'Requires C++: UWorld.WorldType is not exposed to Python.'}


def _extra_environment(all_actors, allowed):
    """Reject extra active environmental contributors; do not delete user-created actors."""
    result = []
    classes = (unreal.LightComponentBase, unreal.ExponentialHeightFogComponent,
               unreal.PostProcessComponent, unreal.SkyAtmosphereComponent, unreal.VolumetricCloudComponent)
    for actor in all_actors:
        if actor in allowed:
            continue
        if isinstance(actor, unreal.PostProcessVolume) and actor.get_editor_property('enabled'):
            result.append(actor.get_path_name())
        for cls in classes:
            for component in actor.get_components_by_class(cls):
                if not component.get_editor_property('visible'):
                    continue
                if isinstance(component, unreal.LightComponentBase) and not component.get_editor_property('affects_world'):
                    continue
                if isinstance(component, unreal.PostProcessComponent) and not component.get_editor_property('enabled'):
                    continue
                result.append(component.get_path_name())
    return result


def setup_lighting():
    lib = unreal.EditorAssetLibrary
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    world = editor.get_editor_world()
    assert not levels.is_in_play_in_editor(), 'Stop PIE before setting up Composition lighting'
    assert world and world.get_path_name().split('.')[0] == MAP, 'Open the dedicated Composition map first'
    assert lib.get_metadata_tag(world, 'CompositionOwner') == OWNER, 'Refusing to modify an unowned map'
    report_path = Path(unreal.Paths.project_saved_dir()) / 'Composition/lighting.json'
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report = {'map': MAP, 'passed': False}
    try:
        blueprint = unreal.load_asset(BLUEPRINT)
        assert blueprint, 'Missing project LevelVisuals blueprint'
        cls = blueprint.generated_class()
        cdo = unreal.get_default_object(cls)
        defaults, default_index = _binding(cdo)
        report['blueprint_default'] = _binding_report(cdo)
        report['blueprint_default']['components'] = _preset_values(defaults[default_index])
        all_actors = list(actors.get_all_level_actors())
        existing = [actor for actor in all_actors if actor.get_actor_label() == LABEL]
        assert len(existing) <= 1, 'Multiple Composition_LevelVisuals actors'
        target = existing[0] if existing else None
        assert not target or target.get_class() == cls, 'Composition_LevelVisuals has an unexpected class'
        before_binding = _binding_report(target if target else cdo)
        presets, _ = _binding(target if target else cdo)
        preserved = {preset.get_path_name(): (preset, _preset_values(preset))
                     for preset in presets + defaults if preset}
        legacy = []
        for label, expected in (('Composition_TestLight', unreal.DirectionalLight),
                                ('Composition_TestSky', unreal.SkyLight)):
            matches = [actor for actor in all_actors if actor.get_actor_label() == label]
            assert len(matches) <= 1 and all(isinstance(actor, expected) for actor in matches), 'Unexpected legacy light: ' + label
            legacy.extend(matches)
        extra = _extra_environment(all_actors, legacy + ([target] if target else []))
        assert not extra, 'Additional environment actors would affect lighting; preserved without edits: ' + ', '.join(extra)

        with unreal.ScopedEditorTransaction('Use shared LevelVisuals for Composition'):
            if not target:
                target = actors.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0), unreal.Rotator(pitch=0, yaw=0, roll=0))
                assert target, 'Could not spawn LevelVisuals'
                target.set_actor_label(LABEL)
                target.set_folder_path('Composition/Lighting')
                target.tags = list(target.tags) + [unreal.Name(OWNER)]
            assert target.apply_lighting(), 'LevelVisuals could not apply its selected DA'
            report['level'] = _check_actor(target)
            _compare(_binding_report(target), before_binding, 'Preserved user binding')
            report['removed_legacy_lights'] = [actor.get_actor_label() for actor in legacy]
            for actor in legacy:
                assert actors.destroy_actor(actor), 'Could not remove legacy sample light'
            extra = _extra_environment(actors.get_all_level_actors(), [target])
            assert not extra, 'Additional active lighting after setup: ' + ', '.join(extra)
            for path, (preset, values) in preserved.items():
                _compare(_preset_values(preset), values, 'Unchanged DA ' + path)
            report['preserved_da_paths'] = list(preserved)
            assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP), 'Could not save Composition map'
        report['loaded_previews'] = inspect_loaded_previews()
        report['passed'] = report['loaded_previews']['passed']
        assert report['passed'], 'A loaded LevelVisuals preview differs from its active DA; see lighting.json'
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        report_path.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    unreal.log('COMPOSITION_LIGHTING_VERIFIED ' + str(report_path))
    return report


if __name__ == '__main__':
    setup_lighting()
