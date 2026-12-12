"""Create owned Composition Maker sample DAs and an isolated editor test map.

Existing DAs are preserved, so rerunning never resets an artist's preset edits.
Run through Scripts/RunEditorPython.py after building AscendCompositionEditor.
"""
import json
import runpy
from pathlib import Path
import unreal

OWNER = 'AscendComposition_v1'
BASE = '/Game/Composition'
MAP = '/Game/Developers/Composition/Maps/L_Composition'
lib = unreal.EditorAssetLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report_dir = Path(unreal.Paths.project_saved_dir()) / 'Composition'
report_dir.mkdir(parents=True, exist_ok=True)

def data_asset(name, folder, cls):
    path = folder + '/' + name
    if lib.does_asset_exist(path):
        result = lib.load_asset(path)
        assert isinstance(result, cls), 'Unexpected asset class: ' + path
        return result, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    result = assets.create_asset(name, folder, cls, factory)
    assert result, path
    lib.set_metadata_tag(result, 'CompositionOwner', OWNER)
    return result, True

prop_specs = [
    ('Crate', '封盖木箱', 'SM_Civ_Crate_Closed_75535881d052', .3, 90),
    ('Bottle', '玻璃瓶', 'SM_Bottle_1_d0c8a31db408', .35, 90),
    ('Jar', '陶罐', 'SM_Civ_Jar01_0657a91c6560', .28, 90),
    ('Books', '书本', 'SM_Book_1_LOD0_72f37ff215b6', .45, 0),
    ('Table', '工作桌', 'SM_Table_6_LOD0_64f173e1bb9b', .65, 90),
]
props = {}
for key, label, mesh_name, scale, roll in prop_specs:
    prop, created = data_asset('DA_Prop_' + key, BASE + '/Props', unreal.AscendCompositionProp)
    mesh = lib.load_asset('/Game/ArtAsset/EchoesDemo/Meshes/' + mesh_name)
    assert isinstance(mesh, unreal.StaticMesh), mesh_name
    if created:
        prop.set_editor_property('display_name', label)
        prop.set_editor_property('mesh', mesh)
        prop.set_editor_property('mesh_rotation', unreal.Rotator(pitch=0, yaw=0, roll=roll))
        prop.set_editor_property('mesh_scale', scale)
        prop.set_editor_property('enable_collision', False)
        assert lib.save_loaded_asset(prop, False)
    props[key] = prop

def entry(key, count, place, support, layers=6, fill=False, dense=False, enabled=True):
    e = unreal.AscendCompositionEntry()
    for name, value in dict(prop=props[key], enabled=enabled, count=count, place=place,
                            allow_support=support, max_layer=layers, fill_surface=fill, dense_stack=dense).items():
        e.set_editor_property(name, value)
    return e

P = unreal.AscendCompositionPlace
recipes = {
    'Desk': ('桌面 · 日常陈设', [entry('Table',1,P.FLOOR,True), entry('Crate',2,P.FLOOR,True), entry('Jar',2,P.SURFACE,False,fill=True), entry('Bottle',4,P.SURFACE,False,fill=True), entry('Books',7,P.SURFACE,True,fill=True)]),
    'Warehouse': ('仓储 · 木箱堆', [entry('Crate',18,P.ANY,True,5,True,True), entry('Jar',3,P.FLOOR,False), entry('Bottle',4,P.SURFACE,False), entry('Table',1,P.FLOOR,True,enabled=False), entry('Books',5,P.SURFACE,True,enabled=False)]),
    'Workshop': ('工作室一角', [entry('Table',1,P.FLOOR,True), entry('Crate',5,P.ANY,True), entry('Jar',4,P.ANY,False), entry('Bottle',4,P.SURFACE,False,fill=True), entry('Books',3,P.SURFACE,True,fill=True)]),
}
presets = {}
for key, (label, entries) in recipes.items():
    preset, created = data_asset('DA_Composition_' + key, BASE + '/Presets', unreal.AscendCompositionPreset)
    if created:
        preset.set_editor_property('display_name', label)
        preset.set_editor_property('entries', entries)
        assert lib.save_loaded_asset(preset, False)
    presets[key] = preset

# Save user work before changing maps; this does not reset any existing level.
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
if lib.does_asset_exist(MAP):
    assert levels.load_level(MAP)
    world = editor.get_editor_world()
    assert lib.get_metadata_tag(world, 'CompositionOwner') == OWNER, 'Refusing to modify unowned map'
else:
    assert levels.new_level(MAP, False)
    world = editor.get_editor_world()
    lib.set_metadata_tag(world, 'CompositionOwner', OWNER)
    world.get_world_settings().set_editor_property('default_game_mode', unreal.GameModeBase.static_class())

existing = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
def cube(label, location, scale):
    if label in existing:
        return existing[label]
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
    actor.set_actor_label(label)
    actor.tags = [unreal.Name(OWNER)]
    actor.static_mesh_component.set_static_mesh(lib.load_asset('/Engine/BasicShapes/Cube'))
    actor.static_mesh_component.set_collision_profile_name('BlockAll')
    actor.set_actor_scale3d(unreal.Vector(*scale))
    return actor

cube('Composition_TestFloor', (0, 0, -25), (30, 30, .5))
cube('Composition_TestObstacle', (235, 150, 50), (.8, .8, 1))

composition = next((a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendCompositionActor)), None)
if not composition:
    composition = unreal.AscendCompositionEditorLibrary.create_composition()
    composition.set_actor_label('Composition_Desk')
    composition.set_editor_property('preset', presets['Desk'])
    composition.set_editor_property('lock_seed', True)
    composition.set_editor_property('seed', 184206)
    result = unreal.AscendCompositionEditorLibrary.generate(composition)
    assert result is not None, 'Initial composition generation failed'
    unreal.log('COMPOSITION_GENERATE ' + str(result))
scripts = Path(unreal.Paths.project_dir()) / 'Scripts'
runpy.run_path(str(scripts / 'SetupCompositionAppearance.py'))['apply_appearance'](preserve_existing=True)
runpy.run_path(str(scripts / 'SetupCompositionLighting.py'))['setup_lighting']()
actors.set_selected_level_actors([composition])
editor.set_level_viewport_camera_info(unreal.Vector(650, -800, 650), unreal.Rotator(pitch=-30, yaw=130, roll=0))
assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.AscendCompositionEditorLibrary.open_workbench()
(report_dir / 'setup.json').write_text(json.dumps({
    'map': MAP, 'actor': composition.get_path_name(), 'presets': {k:v.get_path_name() for k,v in presets.items()},
    'props': {k:v.get_path_name() for k,v in props.items()},
    'note': 'Sample orientations and visual quality require viewport inspection; source meshes are unchanged.'
}, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('COMPOSITION_SETUP_COMPLETE')
