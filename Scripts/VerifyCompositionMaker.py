"""Exercise the real sample DAs, then reload the saved owned map without saving test changes."""
import json
import math
from pathlib import Path
import unreal

lib = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = '/Game/Developers/Composition/Maps/L_Composition'
world = editor.get_editor_world()
assert not levels.is_in_play_in_editor(), 'Stop PIE before verifying the editor tool'
assert world.get_path_name().split('.')[0] == MAP, 'Run only in the dedicated Composition test map'
assert lib.get_metadata_tag(world, 'CompositionOwner') == 'AscendComposition_v1', 'Run only in the owned Composition test map'
actor = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendCompositionActor))
api = unreal.AscendCompositionEditorLibrary
out = Path(unreal.Paths.project_saved_dir()) / 'Composition'
out.mkdir(parents=True, exist_ok=True)
backup = str(out / 'before-verification.json')
msg = api.export_json(actor, backup)
assert msg is not None, 'Could not export the pre-verification diagnostic JSON'
rows = []
failure = None
restored = False
material_props_checked = set()
baked_material_items = 0


def asset_path(value):
    return value.get_path_name() if value else None


def material_paths(value):
    return tuple(asset_path(material) for material in value.get_editor_property('material_overrides'))


def vector(value):
    return (float(value.x), float(value.y), float(value.z))


def transform(value):
    rotation = value.get_editor_property('rotation')
    return (vector(value.get_editor_property('translation')),
            (float(rotation.x), float(rotation.y), float(rotation.z), float(rotation.w)),
            vector(value.get_editor_property('scale3d')))


def transforms(record):
    # UE's Struct.__str__ includes its native pointer. Compare numeric values, never wrapper addresses.
    return [(x.get_editor_property('mesh').get_path_name(), transform(x.get_editor_property('transform')),
             transform(x.get_editor_property('mesh_local_transform')), x.get_editor_property('level'),
             x.get_editor_property('entry_index'), material_paths(x))
            for x in record.get_editor_property('items')]


def same_transform(a, b):
    # Quaternion q and -q represent the same rotation; transform composition can choose either sign.
    close = lambda x, y: math.isclose(x, y, rel_tol=1e-6, abs_tol=1e-3)
    return (all(close(x, y) for x, y in zip(a[0] + a[2], b[0] + b[2]))
            and min(sum((x - y) ** 2 for x, y in zip(a[1], b[1])),
                    sum((x + y) ** 2 for x, y in zip(a[1], b[1]))) < 1e-8)


def item_expectations(target, record, check_prop=False):
    placement = target.get_actor_transform()
    placement.set_editor_property('scale3d', unreal.Vector(1, 1, 1))  # GetPlacementTransform ignores actor range scale.
    result = []
    for item in record.get_editor_property('items'):
        mesh = item.get_editor_property('mesh')
        overrides = material_paths(item)
        prop = item.get_editor_property('prop')
        if check_prop:
            assert prop and overrides == material_paths(prop), 'Generated item lost its DA material snapshot'
            assert any(overrides), 'Real prop has no source material override: ' + asset_path(prop)
            material_props_checked.add(asset_path(prop))
        defaults = tuple(asset_path(slot.get_editor_property('material_interface'))
                         for slot in mesh.get_editor_property('static_materials'))
        materials = tuple(overrides[slot] if slot < len(overrides) and overrides[slot] else
                          defaults[slot] if slot < len(defaults) else None
                          for slot in range(max(len(defaults), len(overrides))))
        local = unreal.MathLibrary.compose_transforms(item.get_editor_property('mesh_local_transform'),
                                                      item.get_editor_property('transform'))
        result.append(dict(mesh=asset_path(mesh), prop=asset_path(prop), label=item.get_editor_property('label'),
                           transform=transform(unreal.MathLibrary.compose_transforms(local, placement)),
                           materials=materials))
    return result


def check_component(component, expected, context):
    assert asset_path(component.get_editor_property('static_mesh')) == expected['mesh'], context + ': mesh mismatch'
    assert same_transform(transform(component.get_world_transform()), expected['transform']), context + ': transform mismatch'
    actual = tuple(asset_path(component.get_material(slot)) for slot in range(component.get_num_materials()))
    assert actual == expected['materials'], (context + ': material slots mismatch', actual, expected['materials'])


def check_preview_materials(target, record, check_prop=False):
    expected = item_expectations(target, record, check_prop)
    # PreviewComponents is native bookkeeping, not a Python-exposed property. GetComponents
    # has no ordering contract, so claim one tagged mesh/transform match for each record index.
    components = [component for component in target.get_components_by_class(unreal.StaticMeshComponent)
                  if component.component_has_tag('AscendCompositionPreview')]
    assert len(components) == len(expected), 'Preview material/item mapping count mismatch'
    for index, item in enumerate(expected):
        matching = [slot for slot, component in enumerate(components)
                    if asset_path(component.get_editor_property('static_mesh')) == item['mesh']
                    and same_transform(transform(component.get_world_transform()), item['transform'])]
        assert matching, 'No real preview mesh/transform matches record item ' + str(index)
        # Identical mesh poses can occur in authored records; disambiguate by material slots.
        if len(matching) > 1:
            matching = [slot for slot in matching
                        if tuple(asset_path(components[slot].get_material(material_slot))
                                 for material_slot in range(components[slot].get_num_materials())) == item['materials']]
            assert matching, 'Duplicate-pose preview material mapping failed for item ' + str(index)
        check_component(components.pop(matching[0]), item, 'Preview item ' + str(index))
    assert not components, 'Unmatched preview components remain'
    return len(expected)


def check_baked_materials(previous_paths, expected):
    remaining = list(expected)
    spawned = [a for a in actors.get_all_level_actors() if a.get_path_name() not in previous_paths]
    assert len(spawned) == len(remaining), 'Real-asset bake actor count mismatch'
    for baked in spawned:
        assert isinstance(baked, unreal.StaticMeshActor), 'Bake produced an unexpected actor type'
        component = baked.static_mesh_component
        actual_transform = transform(component.get_world_transform())
        matching = [index for index, item in enumerate(remaining)
                    if asset_path(component.get_editor_property('static_mesh')) == item['mesh']
                    and baked.get_actor_label() == item['label'] and same_transform(actual_transform, item['transform'])]
        assert matching, 'Baked mesh/label/transform does not match any record item: ' + baked.get_path_name()
        check_component(component, remaining.pop(matching[0]), 'Baked actor ' + baked.get_path_name())
    assert not remaining, 'Some record items were not baked'
    return len(spawned)


def preview_count(target):
    return sum(component.component_has_tag('AscendCompositionPreview')
               for component in target.get_components_by_class(unreal.StaticMeshComponent))


def snapshot(target):
    preset = target.get_editor_property('preset')
    box = target.get_editor_property('range')
    return dict(
        preset=preset.get_path_name() if preset else None,
        controls={name: target.get_editor_property(name)
                  for name in ('seed', 'lock_seed', 'override_naturalness', 'naturalness', 'use_rules', 'active_record')},
        # export_text includes persisted cache fields as well as the record data, with no native pointers.
        records=[record.export_text() for record in target.get_editor_property('records')],
        range_transform=transform(box.get_relative_transform()),
        range_extent=vector(box.get_unscaled_box_extent()),
        preview_components=preview_count(target))


# JSON is a diagnostic artifact only: importing it intentionally drops thumbnail caches and resets preview visibility.
# Saving/reloading the map restores every serialized field instead, including baked-preview visibility and thumbnails.
assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP), 'Could not save the pre-verification map'
before = snapshot(actor)
actor_path = actor.get_path_name()
camera = editor.get_level_viewport_camera_info()
record = None
duplicate = None

try:
    # The saved map retains the original history; make room for all 12 cases irrespective of existing tray usage.
    while len(actor.get_editor_property('records')):
        assert api.select_record(actor, 0)
        assert api.delete_record(actor)
    for key in ('Desk', 'Warehouse', 'Workshop'):
        preset = lib.load_asset('/Game/Composition/Presets/DA_Composition_' + key)
        assert isinstance(preset, unreal.AscendCompositionPreset), 'Missing sample preset: ' + key
        actor.set_editor_property('preset', preset)
        actor.set_editor_property('lock_seed', True)
        actor.set_editor_property('override_naturalness', True)
        for nature in (0.0, 0.85):
            actor.set_editor_property('naturalness', nature)
            for seed in (42, 184206):
                actor.set_editor_property('seed', seed)
                # Unreal Python unwraps a bool return plus one out parameter to str | None.
                message = api.generate(actor)
                assert message is not None, 'Generation failed: ' + key
                record = actor.get_editor_property('records')[-1]
                first = transforms(record)
                requested = record.get_editor_property('requested')
                candidates = record.get_editor_property('candidates_tested')
                assert first, 'No objects placed: ' + key + ': ' + message
                assert preview_count(actor) == len(first), 'Generated preview component count mismatch: ' + key
                material_items = check_preview_materials(actor, record, check_prop=True)
                record = None  # Do not keep a struct view into Records while generation can reallocate it.
                duplicate_message = api.generate(actor)
                assert duplicate_message is not None, 'Duplicate generation failed: ' + key
                duplicate = actor.get_editor_property('records')[-1]
                assert first == transforms(duplicate), 'Seed regression: ' + key
                assert check_preview_materials(actor, duplicate, check_prop=True) == material_items
                duplicate = None
                assert api.delete_record(actor)
                rows.append(dict(preset=key, naturalness=nature, seed=seed,
                                 requested=requested, placed=len(first), candidates=candidates, deterministic=True,
                                 material_items_checked=material_items,
                                 message=message))
    assert len(rows) == 12
    required_props = {'/Game/Composition/Props/DA_Prop_' + key + '.DA_Prop_' + key
                      for key in ('Table', 'Crate', 'Bottle', 'Jar', 'Books')}
    assert required_props <= material_props_checked, 'Generation did not exercise all five real prop materials'
    msg = api.export_json(actor, str(out / 'verified-records.json'))
    assert msg is not None, 'Could not export verified records'
    expected_last = transforms(actor.get_editor_property('records')[-1])
    assert api.import_json(actor, str(out / 'verified-records.json')) is not None, 'Real-asset JSON round-trip failed'
    assert len(actor.get_editor_property('records')) == 12, 'Real-asset round-trip changed history size'
    assert transforms(actor.get_editor_property('records')[-1]) == expected_last, 'Real-asset round-trip changed transforms or material snapshots'
    record = actor.get_editor_property('records')[-1]
    check_preview_materials(actor, record, check_prop=True)
    bake_expected = item_expectations(actor, record, check_prop=True)
    assert required_props <= {item['prop'] for item in bake_expected}, 'Bake fixture does not cover all five prop materials'
    record = None
    before_bake = {a.get_path_name() for a in actors.get_all_level_actors()}
    assert api.bake(actor) is not None, 'Real-asset bake rejected a verified record'
    baked_material_items = check_baked_materials(before_bake, bake_expected)
    assert preview_count(actor) == 0, 'Bake left a duplicate managed preview'
except Exception as error:
    failure = str(error)
    raise
finally:
    # UE5.7 source: LevelEditorSubsystem::LoadLevel -> UEditorLoadingAndSavingUtils::LoadMap ->
    # FEditorFileUtils::LoadMap(filename). This path does not save dirty packages or prompt for them;
    # ShouldAbortBecauseOfUnsavedWorld only warns if the world has never existed on disk.
    # Release Python world/actor/struct wrappers before the old world's teardown and GC.
    record = duplicate = actor = world = None
    assert levels.load_level(MAP), 'Could not reload the saved pre-verification map'
    world = editor.get_editor_world()
    actor = next(a for a in actors.get_all_level_actors() if a.get_path_name() == actor_path)
    after = snapshot(actor)
    assert len(after['records']) == len(before['records']), 'Reload changed the saved record count'
    assert after['preview_components'] == before['preview_components'], 'Reload did not reconstruct the saved preview components'
    assert before == after, 'Reload did not preserve the saved workspace data'
    active_index = actor.get_editor_property('active_record')
    records = actor.get_editor_property('records')
    if after['preview_components']:
        assert 0 <= active_index < len(records), 'Visible preview has no active record after reload'
        assert after['preview_components'] == len(records[active_index].get_editor_property('items')), 'Preview/active-record item counts differ after reload'
        check_preview_materials(actor, records[active_index])
    actors.set_selected_level_actors([actor])
    if camera:
        editor.set_level_viewport_camera_info(camera[0], camera[1])
    restored = True
    (out / 'verification.json').write_text(json.dumps({
        'runs': rows, 'restored': restored, 'failure': failure,
        'reload_record_count': len(after['records']), 'reload_preview_components': after['preview_components'],
        'material_props_checked': sorted(material_props_checked), 'baked_material_items_checked': baked_material_items,
        'real_asset_json_and_bake': failure is None
    }, ensure_ascii=False, indent=2), encoding='utf-8')

unreal.log('COMPOSITION_VERIFICATION ' + json.dumps(rows, ensure_ascii=False))
