"""Prepare a DA-driven natural composition in SkyCity's real editor preview."""
import json
from pathlib import Path
import unreal

MAP = '/Game/Maps/SkyCity/L_SkyCity'
OWNER = 'AscendComposition_SkyCity_v1'
BASE = '/Game/Composition/SkyCity'
lib = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
api = unreal.AscendCompositionEditorLibrary
assert not levels.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
if editor.get_editor_world().get_path_name().split('.')[0] != MAP:
    assert levels.load_level(MAP)
world = editor.get_editor_world()
director = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendSkyCityDungeon))
if not director.get_editor_property('rooms'):
    director.build_preview()
rooms = list(director.get_editor_property('rooms'))
assert rooms, 'SkyCity preview did not create islands'
config = director.get_editor_property('config')
tools = unreal.AssetToolsHelpers.get_asset_tools()
# This visible enclosing sky sphere is scenery, not solid placement geometry.
# The composition API already provides an explicit ignore tag for such actors.
for actor in actors.get_all_level_actors():
    if actor.get_actor_label() == 'SkyCity_UltraStylizedGrass_Sky':
        assert isinstance(actor, unreal.StaticMeshActor)
        if not actor.actor_has_tag('CompositionIgnore'):
            actor.modify()
            actor.tags = list(actor.tags) + [unreal.Name('CompositionIgnore')]

def asset(name, folder, cls):
    path = folder + '/' + name
    if lib.does_asset_exist(path):
        obj = lib.load_asset(path)
        assert isinstance(obj, cls) and lib.get_metadata_tag(obj, 'CompositionOwner') == OWNER, path
        return obj, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    obj = tools.create_asset(name, folder, cls, factory)
    assert obj, path
    lib.set_metadata_tag(obj, 'CompositionOwner', OWNER)
    return obj, True

rocks = list(config.get_editor_property('rock_palette'))
trees = list(config.get_editor_property('tree_meshes'))
grasses = list(config.get_editor_property('grass_meshes'))
shrubs = list(config.get_editor_property('shrub_meshes'))
specs = (
    ('RockFlat', '岩石 · 平石', rocks[0].get_editor_property('mesh'), .75, 2),
    ('RockUpright', '岩石 · 立石', rocks[2].get_editor_property('mesh'), .35, 2),
    ('TreeBroadleaf', '树木 · 阔叶树', trees[0], .28, 1),
    ('TreeFir', '树木 · 针叶树', trees[1], .25, 1),
    ('GrassClump', '草丛 · 宽叶丛', grasses[1], .7, 6),
    ('GrassTuft', '草丛 · 小草簇', grasses[0], 1.2, 8),
    ('Shrub', '草丛 · 低灌木', shrubs[0], .13, 2),
)
entries = []
palette_updated = False
for key, label, mesh, scale, count in specs:
    assert isinstance(mesh, unreal.StaticMesh), key
    prop, created = asset('DA_Prop_' + key, BASE + '/Props', unreal.AscendCompositionProp)
    if created or lib.get_metadata_tag(prop, 'SkyCityPaletteInitialized') != OWNER:
        palette_updated = True
        prop.set_editor_property('display_name', label)
        prop.set_editor_property('mesh', mesh)
        prop.set_editor_property('mesh_scale', scale)
        materials = [slot.get_editor_property('material_interface') for slot in mesh.get_editor_property('static_materials')]
        assert materials and all(materials), key + ' has missing materials'
        prop.set_editor_property('material_overrides', materials)
        prop.set_editor_property('allow_random_scale', True)
        prop.set_editor_property('min_scale', .9)
        prop.set_editor_property('max_scale', 1.1)
        prop.set_editor_property('enable_collision', False)
        lib.set_metadata_tag(prop, 'SkyCityPaletteInitialized', OWNER)
        assert lib.save_loaded_asset(prop, False)
    entry = unreal.AscendCompositionEntry()
    for name, value in dict(prop=prop, count=count, place=unreal.AscendCompositionPlace.FLOOR,
                            max_layer=1, allow_support=False, enabled=key.startswith(('Rock', 'Tree'))).items():
        entry.set_editor_property(name, value)
    entries.append(entry)
preset, created = asset('DA_Composition_SkyCity_Nature', BASE + '/Presets', unreal.AscendCompositionPreset)
if created:
    preset.set_editor_property('display_name', 'SkyCity · 岩石 / 树木')
    preset.set_editor_property('entries', entries)
    settings = preset.get_editor_property('settings')
    settings.set_editor_property('gap', 8.)
    settings.set_editor_property('max_layers', 1)
    settings.set_editor_property('ground_height_tolerance', 1.)
    settings.set_editor_property('candidates_per_item', 512)
    settings.set_editor_property('candidate_budget', 100000)
    settings.set_editor_property('ignored_obstacle_component_tags', [unreal.Name('SkyCityGrass'), unreal.Name('SkyCityGroundCover'), unreal.Name('SkyCityReeds')])
    preset.set_editor_property('settings', settings)
    assert lib.save_loaded_asset(preset, False)
elif lib.get_metadata_tag(preset, 'SkyCityBackgroundLayersInitialized') != OWNER:
    settings = preset.get_editor_property('settings')
    settings.set_editor_property('ignored_obstacle_component_tags', [unreal.Name('SkyCityGrass'), unreal.Name('SkyCityGroundCover'), unreal.Name('SkyCityReeds')])
    preset.set_editor_property('settings', settings)
if lib.get_metadata_tag(preset, 'SkyCityBackgroundLayersInitialized') != OWNER:
    lib.set_metadata_tag(preset, 'SkyCityBackgroundLayersInitialized', OWNER)
    assert lib.save_loaded_asset(preset, False)
if lib.get_metadata_tag(preset, 'SkyCityTreesAndRocksOnly') != OWNER:
    current_entries = list(preset.get_editor_property('entries'))
    for entry in current_entries:
        prop_name = entry.get_editor_property('prop').get_name()
        if prop_name in ('DA_Prop_GrassClump', 'DA_Prop_GrassTuft', 'DA_Prop_Shrub'):
            entry.set_editor_property('enabled', False)
    preset.set_editor_property('entries', current_entries)
    lib.set_metadata_tag(preset, 'SkyCityTreesAndRocksOnly', OWNER)
    assert lib.save_loaded_asset(preset, False)
    palette_updated = True
if str(preset.get_editor_property('display_name')) == 'SkyCity · 岩石 / 树木 / 草丛':
    preset.set_editor_property('display_name', 'SkyCity · 岩石 / 树木')
    assert lib.save_loaded_asset(preset, False)

composition = next((a for a in actors.get_all_level_actors()
                    if isinstance(a, unreal.AscendCompositionActor) and a.actor_has_tag(OWNER)), None)
created_actor = composition is None
if created_actor:
    composition = actors.spawn_actor_from_class(unreal.AscendCompositionActor, unreal.Vector())
    composition.set_actor_label('Composition_SkyCity_Nature')
    composition.set_folder_path('Composition/SkyCity')
    composition.tags = list(composition.tags) + [unreal.Name(OWNER)]
    composition.set_editor_property('preset', preset)
    composition.set_editor_property('lock_seed', True)
    composition.set_editor_property('seed', 20261017)
    # The first island has a flat clearing; trees fit within the flat-ground band.
    room = rooms[0]
    room_id = room.get_editor_property('id')
    center = director.get_room_clearing_location(room_id)
    radius = float(room.get_editor_property('safe_core_radius')) * .56
    composition.set_actor_location(center, False, False)
    box = composition.get_editor_property('range')
    box.set_box_extent(unreal.Vector(radius * .707, radius * .707, 500.))
    box.set_relative_location(unreal.Vector(0, 0, 500.), False, False)
    result = api.generate(composition)
    assert result is not None, 'SkyCity generation failed'
elif palette_updated or not any(record.get_editor_property('items') for record in composition.get_editor_property('records')):
    result = api.generate(composition)
    assert result is not None, 'SkyCity generation failed'
else:
    result = 'Preserved existing SkyCity composition and artist settings'

records = composition.get_editor_property('records')
active = composition.get_editor_property('active_record')
record = records[active] if 0 <= active < len(records) else None
report = {'map': MAP, 'actor': composition.get_path_name(), 'preset': preset.get_path_name(),
          'created_actor': created_actor, 'generation_message': str(result),
          'location': composition.get_actor_location().export_text(),
          'range': composition.get_editor_property('range').get_unscaled_box_extent().export_text(),
          'placed': len(record.get_editor_property('items')) if record else 0,
          'requested': record.get_editor_property('requested') if record else 0,
          'issues': [issue.export_text() for issue in record.get_editor_property('issues')] if record else [],
          'skycity_preview_seed': director.get_editor_property('run_seed'),
          'preview_rooms': len(rooms),
          'props': [{'name': key, 'mesh': mesh.get_path_name(), 'scale': scale} for key, label, mesh, scale, count in specs]}
out = Path(unreal.Paths.project_saved_dir()) / 'Composition/SkyCity'
out.mkdir(parents=True, exist_ok=True)
(out / 'setup.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
actors.set_selected_level_actors([composition])
center = composition.get_actor_location()
editor.set_level_viewport_camera_info(center + unreal.Vector(1300, -1600, 1400), unreal.Rotator(pitch=-32, yaw=129, roll=0))
assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
api.open_workbench()
unreal.log('SKYCITY_COMPOSITION_READY ' + json.dumps(report, ensure_ascii=False))
