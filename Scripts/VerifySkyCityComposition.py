"""Verify real SkyCity placement/materials, then capture the selected test group."""
import json
from pathlib import Path
import unreal

MAP = '/Game/Maps/SkyCity/L_SkyCity'
OWNER = 'AscendComposition_SkyCity_v1'
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = editor.get_editor_world()
assert world.get_path_name().split('.')[0] == MAP and not levels.is_in_play_in_editor()
target = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendCompositionActor) and a.actor_has_tag(OWNER))
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.CameraActor) and actor.get_actor_label() == 'Composition_SkyCity_Capture_Temporary':
        assert actors.destroy_actor(actor)
api = unreal.AscendCompositionEditorLibrary
out = Path(unreal.Paths.project_saved_dir()).resolve() / 'Composition/SkyCity'
out.mkdir(parents=True, exist_ok=True)

def path(obj):
    return obj.get_path_name() if obj else None

def signature(record):
    return [(path(item.get_editor_property('mesh')), item.get_editor_property('transform').export_text(),
             item.get_editor_property('mesh_local_transform').export_text(),
             [path(m) for m in item.get_editor_property('material_overrides')])
            for item in record.get_editor_property('items')]

def active():
    return target.get_editor_property('records')[target.get_editor_property('active_record')]

rows = []
best = None
original_paths = {a.get_path_name() for a in actors.get_all_level_actors()}
try:
    for seed in (20261017, 42, 184206):
        target.set_editor_property('seed', seed)
        assert api.generate(target) is not None
        record = active()
        first = signature(record)
        counts = {}
        for item in record.get_editor_property('items'):
            key = path(item.get_editor_property('prop'))
            counts[key] = counts.get(key, 0) + 1
            assert all(item.get_editor_property('material_overrides')), key + ': missing material'
        expected_counts = {entry.get_editor_property('prop').get_path_name(): entry.get_editor_property('count')
                           for entry in target.get_editor_property('preset').get_editor_property('entries')
                           if entry.get_editor_property('enabled')}
        assert counts == expected_counts, 'Some rock/tree variants were not placed in their requested quantities'
        assert all('/DA_Prop_Rock' in key or '/DA_Prop_Tree' in key for key in counts), 'Grass or shrubs were generated'
        row = {'seed': seed, 'placed': len(first), 'requested': record.get_editor_property('requested'), 'counts': counts}
        record = None
        index = target.get_editor_property('active_record')
        if best is None or len(first) > best[0]:
            best = (len(first), index, seed)
        assert api.generate(target) is not None
        assert signature(active()) == first, 'SkyCity seed does not reproduce placement/materials'
        assert api.delete_record(target)
        rows.append(row)
    assert api.select_record(target, best[1])
    target.set_editor_property('seed', best[2])
    expected = signature(active())
    assert api.export_json(target, str(out / 'SkyCityNature.json')) is not None
    assert api.import_json(target, str(out / 'SkyCityNature.json')) is not None
    assert signature(active()) == expected, 'JSON changed placement or materials'
    expected_materials = sorted((mesh, tuple(materials)) for mesh, transform, local, materials in expected)
    assert api.bake(target) is not None, 'Real SkyCity ground/obstacle validation rejected bake'
    baked = [a for a in actors.get_all_level_actors() if a.get_path_name() not in original_paths]
    assert len(baked) == best[0]
    actual_materials = []
    for actor in baked:
        assert isinstance(actor, unreal.StaticMeshActor)
        component = actor.static_mesh_component
        actual_materials.append((path(component.get_editor_property('static_mesh')),
                                 tuple(path(component.get_material(i)) for i in range(component.get_num_materials()))))
    assert sorted(actual_materials) == expected_materials, 'Baked material slots differ from the record'
finally:
    for actor in actors.get_all_level_actors():
        if actor.get_path_name() not in original_paths and isinstance(actor, unreal.StaticMeshActor):
            assert actors.destroy_actor(actor)
    if best:
        assert api.select_record(target, best[1])

assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
report = {'passed': True, 'map': MAP, 'runs': rows, 'selected_seed': best[2], 'selected_count': best[0],
          'json_round_trip': True, 'bake_ground_and_obstacles_validated': True,
          'baked_materials_verified': True, 'editable_preview_restored': True,
          'grass_and_shrubs_disabled': True,
          'preview_component_count': sum(c.component_has_tag('AscendCompositionPreview')
                                       for c in target.get_components_by_class(unreal.StaticMeshComponent))}
(out / 'verification.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
actors.set_selected_level_actors([target])
api.open_workbench()

unreal.log('SKYCITY_NATURE_VERIFIED ' + json.dumps(report, ensure_ascii=False))
