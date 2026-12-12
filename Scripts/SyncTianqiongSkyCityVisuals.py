"""Use the saved SkyCity scene and its shared grass assets as Tianqiong's source.

No shared source asset is edited. Rerunning replaces only the owned presentation
actors; route geometry, gameplay actors and the other Journey maps are preserved.
"""
import json
from pathlib import Path
import unreal

SOURCE_MAP = '/Game/Maps/SkyCity/L_SkyCity'
TARGET_MAP = '/Game/Maps/Journey/L_Tianqiong'
TAG = 'TianqiongSkyCityVisuals.v1'
ACTOR_PAIRS = {
    'SkyCity_LevelVisuals': 'Tianqiong_LevelVisuals',
    'SkyCity_UltraStylizedGrass_Sky': 'Tianqiong_UltraStylizedGrass_Sky',
    'SkyCity_MeadowWave': 'Tianqiong_MeadowWave',
    'SkyCity_WindField': 'Tianqiong_WindField',
}
OLD_LIGHTS = {'Journey_Sun', 'Journey_SkyLight', 'Journey_PaintedSky', 'Journey_Exposure'}


def value_data(value):
    if isinstance(value, (unreal.Vector, unreal.IntVector)):
        return [value.x, value.y, value.z]
    return value


def shared_soil_material(source, definition):
    # SkyCity's live paths are the soil branch of its meadow material; its old
    # standalone PathMaterial is a flat blockout. Reuse that same soil branch on
    # Journey's existing road geometry, inheriting all original texture/tint values.
    path = '/Game/Journey/Tianqiong/MI_JourneySkyCitySoil'
    material = unreal.load_asset(path)
    if not material:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_JourneySkyCitySoil', '/Game/Journey/Tianqiong', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit = unreal.MaterialEditingLibrary
    edit.set_material_instance_parent(material, source.get_editor_property('ground_material'))
    extent = max(p.get_editor_property('center').length() + p.get_editor_property('half_size').length() for p in definition.get_editor_property('land_patches')) + 2000
    for key, value in {'SkyIslandIntegratedPaths': 1., 'CourtRadius': extent, 'ComposedPaths': 0., 'IsCliff': 0.}.items():
        edit.set_material_instance_scalar_parameter_value(material, key, value)
    edit.update_material_instance(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material, False)
    return material


def sync_scene(wind_only=False):
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    assert not level.is_in_play_in_editor()
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    assert level.load_level(TARGET_MAP)
    world = editor.get_editor_world()
    source_world = unreal.load_asset(SOURCE_MAP)
    source = {a.get_actor_label(): a for a in unreal.GameplayStatics.get_all_actors_of_class(source_world, unreal.Actor)}
    pairs = {k: v for k, v in ACTOR_PAIRS.items() if not wind_only or k in ('SkyCity_MeadowWave', 'SkyCity_WindField')}
    assert all(k in source for k in pairs), 'Missing SkyCity source actor'
    # Duplicate whole authored actors to retain Blueprint component settings and
    # every wind parameter, including values added to those systems later.
    copies = []
    for source_label in pairs:
        duplicated = actors.duplicate_actors([source[source_label]], world, unreal.Vector())
        assert len(duplicated) == 1, 'SkyCity actor duplication failed: ' + source_label
        copies.append(duplicated[0])
    for old in list(actors.get_all_level_actors()):
        if old in copies:
            continue
        if old.get_actor_label() in set(pairs.values()) or (not wind_only and old.get_actor_label() in OLD_LIGHTS):
            assert actors.destroy_actor(old)
    for copied, (source_label, target_label) in zip(copies, pairs.items()):
        copied.set_actor_label(target_label)
        copied.set_folder_path('Journey/Wind' if 'WindField' in target_label or 'Wave' in target_label else 'Journey/Lighting')
        copied.tags = list(copied.tags) + [unreal.Name(TAG)]
        if isinstance(copied, unreal.AscendLevelVisuals):
            assert copied.apply_lighting()
            assert copied.time_index == source[source_label].time_index
            assert list(copied.da_list) == list(source[source_label].da_list)
    field_actor = next(a for a in copies if isinstance(a, unreal.AscendWindFieldActor))
    field = field_actor.get_editor_property('field')
    reference = source['SkyCity_WindField'].get_editor_property('field')
    keys = ('world_size', 'grid_resolution', 'environment_wind', 'diffusivity', 'use_manual_center', 'update_preview', 'preview_in_editor')
    for key in keys:
        assert value_data(field.get_editor_property(key)) == value_data(reference.get_editor_property(key)), key
    field.discover_material_consumers()
    field.update_field_once(.016)
    assert level.save_current_level()
    return {'actors': pairs, 'wind': {key: value_data(field.get_editor_property(key)) for key in keys}}


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert not level.is_in_play_in_editor()
    definition = unreal.load_asset('/Game/Journey/Tianqiong/DA_TianqiongTerrain')
    source = unreal.load_asset('/Game/SkyCity/DA_SkyCity')
    assert definition and source
    definition.set_editor_property('sky_city_visual_source', source)
    palette = definition.get_editor_property('palette')
    for key in ('ground_material', 'cliff_material'):
        palette.set_editor_property(key, source.get_editor_property(key))
    palette.set_editor_property('path_material', shared_soil_material(source, definition))
    palette.set_editor_property('grass_mesh', source.get_editor_property('grass_meshes')[0])
    definition.set_editor_property('palette', palette)
    assert unreal.EditorAssetLibrary.save_loaded_asset(definition, False)
    report = sync_scene()
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    terrain = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendJourneyTerrain))
    assert terrain.build_preview()
    next(c for c in terrain.get_components_by_class(unreal.ProceduralMeshComponent) if c.get_name() == 'JourneyTrails').set_cast_shadow(False)
    field = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendWindFieldActor)).get_editor_property('field')
    field.discover_material_consumers()
    field.update_field_once(.016)
    assert level.save_current_level()
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    report.update(status='installed', visual_source=source.get_path_name(), vegetation_instances=terrain.get_vegetation_instance_count(), terrain_triangles=terrain.get_terrain_triangle_count())
    Path(unreal.Paths.project_saved_dir(), 'TianqiongSkyCityVisuals.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('TIANQIONG_SKYCITY_VISUALS_SYNCED', report)


if __name__ == '__main__':
    main()
