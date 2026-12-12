"""Apply audited source materials to owned Composition props and record snapshots.

Run after AscendCompositionEditor has been rebuilt, with the owned L_Composition
already open. This script never loads another level, modifies source meshes or
source materials, or changes placement/rules/lighting. SetupCompositionMaker may
import this module and call apply_appearance(preserve_existing=True) after
creating/loading its map. A direct invocation explicitly restores sample materials.
"""
import json
from pathlib import Path
import unreal

OWNER = 'AscendComposition_v1'
INITIALIZED_TAG = 'CompositionAppearanceInitialized'
HISTORY_MIGRATED_TAG = 'CompositionAppearanceHistoryMigrated'
MAP = '/Game/Developers/Composition/Maps/L_Composition'
PROP_ROOT = '/Game/Composition/Props/'
MESH_ROOT = '/Game/ArtAsset/EchoesDemo/Meshes/'
MATERIAL_ROOT = '/Game/ArtAsset/EchoesDemo/Materials/Instances/'

# These are source Renderer assignments from PreviewPlans/mesh_material_bindings.json.
# Each mesh has one source submesh. Civ crate/jar intentionally select the Civ skin;
# the distinct Mountain skins remain available and shared mesh defaults stay intact.
SPECS = (
    ('Table', 'SM_Table_6_LOD0_64f173e1bb9b', 'MI_Table_6_a_ed730d3b4528'),
    ('Crate', 'SM_Civ_Crate_Closed_75535881d052', 'MI_Civ_Crate_59c7c6a301c9'),
    ('Bottle', 'SM_Bottle_1_d0c8a31db408', 'MI_Bottle_f5bd20e8fc17'),
    ('Jar', 'SM_Civ_Jar01_0657a91c6560', 'MI_Civ_Jar_2065da88ae82'),
    ('Books', 'SM_Book_1_LOD0_72f37ff215b6', 'MI_Books_7117e1d6ff4e'),
)


def _path(value):
    return value.get_path_name() if value else None


def _material_paths(value):
    return [_path(x) for x in value.get_editor_property('material_overrides')]


def _source_slots(mesh):
    return [_path(slot.get_editor_property('material_interface'))
            for slot in mesh.get_editor_property('static_materials')]


def _layout_snapshot(actor):
    """Serialize structural fields only; Python wrapper addresses are not evidence."""
    return {
        'actor_transform': actor.get_actor_transform().export_text(),
        'range_transform': actor.get_editor_property('range').get_relative_transform().export_text(),
        'range_extent': actor.get_editor_property('range').get_unscaled_box_extent().export_text(),
        'active_record': actor.get_editor_property('active_record'),
        'records': [
            {
                'id': record.get_editor_property('id').export_text(),
                'name': record.get_editor_property('name'),
                'seed': record.get_editor_property('seed'),
                'items': [
                    {
                        'id': item.get_editor_property('id').export_text(),
                        'parent': item.get_editor_property('parent_id').export_text(),
                        'mesh': _path(item.get_editor_property('mesh')),
                        'prop': _path(item.get_editor_property('prop')),
                        'transform': item.get_editor_property('transform').export_text(),
                        'mesh_local_transform': item.get_editor_property('mesh_local_transform').export_text(),
                        'level': item.get_editor_property('level'),
                    }
                    for item in record.get_editor_property('items')
                ],
            }
            for record in actor.get_editor_property('records')
        ],
    }


def _success(result):
    # A UFUNCTION returning bool plus an FString out parameter becomes (bool, str).
    return bool(result[0]) if isinstance(result, tuple) else bool(result)


def _record_snapshot(actor):
    """Capture every reflected record field, including materials and thumbnail bytes."""
    return [record.export_text() for record in actor.get_editor_property('records')]


def apply_appearance(preserve_existing=False):
    """Apply audited defaults, or preserve an existing override array during setup.

    An array containing only None is intentional: it inherits mesh materials.
    After first setup, an emptied array is also preserved using an initialization
    marker. Setup migrates history once per owned map, then preserves its snapshots.
    An explicit call with False always refreshes history from the current Prop DAs.
    """
    lib = unreal.EditorAssetLibrary
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    api = unreal.AscendCompositionEditorLibrary
    assert not levels.is_in_play_in_editor(), 'Exit PIE before updating Composition appearance'
    world = editor.get_editor_world()
    assert world and world.get_path_name().split('.')[0] == MAP, 'Open the owned L_Composition map first; this script never changes maps'
    assert lib.get_metadata_tag(world, 'CompositionOwner') == OWNER, 'Refusing to modify an unowned map'
    assert hasattr(api, 'refresh_material_overrides'), (
        'Rebuild AscendCompositionEditor first: Records/Items are VisibleAnywhere '
        '(CPF_EditConst), so Python set_editor_property cannot update their snapshots. '
        'The checked RefreshMaterialOverrides editor API is required.'
    )

    # Resolve every dependency and ownership constraint before modifying anything.
    prepared = []
    for key, mesh_name, material_name in SPECS:
        prop_path = PROP_ROOT + 'DA_Prop_' + key
        prop = lib.load_asset(prop_path)
        assert isinstance(prop, unreal.AscendCompositionProp), 'Missing prop DA: ' + prop_path
        assert lib.get_metadata_tag(prop, 'CompositionOwner') == OWNER, 'Refusing to edit unowned prop: ' + prop_path
        mesh = prop.get_editor_property('mesh')
        assert isinstance(mesh, unreal.StaticMesh), 'Missing prop mesh: ' + prop_path
        assert mesh.get_path_name().split('.')[0] == MESH_ROOT + mesh_name, (
            'Prop mesh was changed; do not apply the sample material to another model: ' + prop_path
        )
        slots = _source_slots(mesh)
        assert len(slots) == 1, 'Unexpected source material slots: ' + mesh.get_path_name()
        material = lib.load_asset(MATERIAL_ROOT + material_name)
        assert isinstance(material, unreal.MaterialInterface), 'Missing audited material: ' + material_name
        # Access also detects an old runtime module before any DA is changed.
        old_materials = _material_paths(prop)
        prepared.append((key, prop, mesh, material, slots, old_materials))

    compositions = [a for a in actor_subsystem.get_all_level_actors()
                    if isinstance(a, unreal.AscendCompositionActor)]
    refresh_history = (not preserve_existing or
                       lib.get_metadata_tag(world, HISTORY_MIGRATED_TAG) != OWNER)
    before = {a.get_path_name(): _layout_snapshot(a) for a in compositions}
    before_records = ({a.get_path_name(): _record_snapshot(a) for a in compositions}
                      if not refresh_history else {})
    changed_props = []
    refresh_messages = []
    with unreal.ScopedEditorTransaction('Composition Maker: apply source material appearance'):
        for key, prop, mesh, material, slots, old_materials in prepared:
            initialized = lib.get_metadata_tag(prop, INITIALIZED_TAG) == OWNER
            keep_current = preserve_existing and (old_materials or initialized)
            changed = False
            if not keep_current and old_materials != [material.get_path_name()]:
                prop.modify()
                prop.set_editor_property('material_overrides', [material])
                assert _material_paths(prop) == [material.get_path_name()], 'Prop material override did not persist: ' + key
                changed = True
            if not initialized:
                if not changed:
                    prop.modify()
                lib.set_metadata_tag(prop, INITIALIZED_TAG, OWNER)
                changed = True
            if changed:
                changed_props.append(prop)
        if refresh_history:
            for actor in compositions:
                result = api.refresh_material_overrides(actor)
                assert _success(result), 'Record appearance refresh failed: ' + str(result)
                refresh_messages.append({'actor': actor.get_path_name(), 'result': str(result)})

    # The migration may only change material slots and derived thumbnail caches.
    item_count = 0
    for actor in compositions:
        assert _layout_snapshot(actor) == before[actor.get_path_name()], 'Appearance migration unexpectedly changed composition placement'
        if not refresh_history:
            assert _record_snapshot(actor) == before_records[actor.get_path_name()], (
                'Repeated setup changed an existing record snapshot, material, or thumbnail'
            )
        for record in actor.get_editor_property('records'):
            for item in record.get_editor_property('items'):
                prop = item.get_editor_property('prop')
                if refresh_history and prop:
                    assert _material_paths(item) == _material_paths(prop), 'A record still has stale prop material overrides'
                item_count += 1
    for key, prop, mesh, material, slots, old_materials in prepared:
        assert _source_slots(mesh) == slots, 'Shared source mesh was modified: ' + mesh.get_path_name()

    # Mark migration only after verification succeeds, and save the marker with the map.
    if refresh_history and lib.get_metadata_tag(world, HISTORY_MIGRATED_TAG) != OWNER:
        world.modify()
        lib.set_metadata_tag(world, HISTORY_MIGRATED_TAG, OWNER)
    for prop in changed_props:
        assert lib.save_loaded_asset(prop, False), 'Could not save prop DA: ' + prop.get_path_name()
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP), 'Could not save the owned Composition map'
    report = {
        'map': MAP,
        'preserve_existing': preserve_existing,
        'props_changed': len(changed_props),
        'history_refreshed': refresh_history,
        'history_snapshots_preserved': not refresh_history,
        'compositions_refreshed': len(refresh_messages),
        'record_items_verified': item_count,
        'bindings': [{'prop': prop.get_path_name(), 'mesh': mesh.get_path_name(),
                      'material_overrides': _material_paths(prop), 'audited_default': material.get_path_name()}
                     for key, prop, mesh, material, slots, old_materials in prepared],
        'refresh_results': refresh_messages,
        'source_meshes_unchanged': True,
        'placement_unchanged': True,
        'note': 'Reuses audited textured opaque preview materials; original Unity shader behavior is not reconstructed.',
    }
    output = Path(unreal.Paths.project_saved_dir()) / 'Composition'
    output.mkdir(parents=True, exist_ok=True)
    (output / 'appearance.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    unreal.log('COMPOSITION_APPEARANCE_COMPLETE ' + json.dumps(report, ensure_ascii=False))
    return report


if __name__ == '__main__':
    apply_appearance()
