"""Install the fixed first chapter, independent short dungeon and next-region vista.

Creates owned assets/maps once; reruns preserve authored tuning and level placement.
Never edits StarterMap or the original SkyCity config/map.
"""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
LIB = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LEVEL = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert not LEVEL.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
BASE = '/Game/Journey/Tianqiong'
MAPS = '/Game/Maps/Journey'
OWNER = 'TianqiongJourney.v1'


def load(path):
    value = unreal.load_asset(path)
    assert value, path
    return value


def asset(name, cls):
    path = BASE + '/' + name
    if LIB.does_asset_exist(path):
        return load(path), False
    LIB.make_directory(BASE)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    value = TOOLS.create_asset(name, BASE, cls, factory)
    assert value, path
    LIB.set_metadata_tag(value, 'JourneyOwner', OWNER)
    return value, True


def save(value):
    assert LIB.save_loaded_asset(value, only_if_is_dirty=False)


definition, created = asset('DA_TianqiongJourney', unreal.AscendJourneyDefinition)
if created:
    save(definition)

palette = dict(
    ground_material='/Game/ArtAsset/Scene/SkyIsland/Materials/MI_SkyIsland_Meadow',
    cliff_material='/Game/ArtAsset/Scene/SkyIsland/Materials/MI_SkyIsland_MeadowCliff',
    path_material='/Game/ArtAsset/Scene/SkyIsland/Materials/MI_SkyIsland_Path',
    water_material='/Game/ArtAsset/Scene/SkyIsland/Materials/Water/MI_SkyIsland_ShallowWater',
    waterfall_material='/Game/ArtAsset/Scene/SkyIsland/Materials/Water/M_SkyIsland_Waterfall',
    cloud_material='/Game/ArtAsset/Scene/SkyCityMaterials/MI_SkyCity_Cloud',
    bridge_mesh='/Game/ArtAsset/Scene/Architecture/SM_SkyCity_Bridge',
    tree_mesh='/Game/ArtAsset/Scene/SkyIsland/Foliage/SM_SkyGarden_Broadleaf',
    grass_mesh='/Game/UltraStylizedGrass/Meshes/GeometryBased/sm_grass_03',
    rock_mesh='/Game/ArtAsset/Scene/SkyIsland/Rock/Boulder/SM_SkyRock_A03_MO_Rock_Med_E',
    house_mesh='/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',
    windmill_mesh='/Game/ArtAsset/EchoesDemo/Meshes/SM_SM_AM_C_Windmills_01_09882f5f1db6',
    ruin_mesh='/Game/ArtAsset/Scene/SkyIsland/Architecture/SM_SkyGarden_Ruin',
    lamp_mesh='/Game/ArtAsset/Scene/Props/SM_SkyCity_Lantern',
    platform_mesh='/Game/ArtAsset/Scene/Architecture/SM_SkyCity_TravelDais',
    cloud_mesh='/Game/ArtAsset/Scene/Props/SM_SkyCity_CloudCluster')
terrains = []
for name, tide in [('DA_TianqiongTerrain', False), ('DA_MirrorTideEntryTerrain', True)]:
    terrain, fresh = asset(name, unreal.AscendJourneyTerrainDefinition)
    if fresh or LIB.get_metadata_tag(terrain, 'TerrainPaletteReady') != OWNER:
        terrain.set_editor_property('mirror_tide_entry', tide)
        style = terrain.get_editor_property('palette')
        for field, path in palette.items():
            if not style.get_editor_property(field):
                style.set_editor_property(field, load(path))
        terrain.set_editor_property('palette', style)
        LIB.set_metadata_tag(terrain, 'TerrainPaletteReady', OWNER)
        save(terrain)
    assert terrain.is_valid_definition()
    terrains.append(terrain)

short_path = BASE + '/DA_SkyCitySideHall'
if not LIB.does_asset_exist(short_path):
    short = LIB.duplicate_asset('/Game/SkyCity/DA_SkyCity', short_path)
    assert short
    short.set_editor_property('floor_count', 1)
    short.set_editor_property('min_islands_per_floor', 6)
    short.set_editor_property('max_islands_per_floor', 7)
    LIB.set_metadata_tag(short, 'JourneyOwner', OWNER)
    save(short)
short = load(short_path)

mode_path = BASE + '/BP_JourneyGameMode'
if not LIB.does_asset_exist(mode_path):
    mode = LIB.duplicate_asset('/Game/Blueprints/BP_AscendGameMode', mode_path)
    assert mode
    mode_class = unreal.load_class(None, mode_path + '.BP_JourneyGameMode_C')
    cdo = unreal.get_default_object(mode_class)
    cdo.set_editor_property('default_pawn_class', unreal.load_class(None, '/Game/Blueprints/BP_AscendSaber.BP_AscendSaber_C'))
    unreal.BlueprintEditorLibrary.compile_blueprint(mode)
    LIB.set_metadata_tag(mode, 'JourneyOwner', OWNER)
    save(mode)
mode_class = unreal.load_class(None, mode_path + '.BP_JourneyGameMode_C')
assert mode_class


def spawn(cls, label, location=None, rotation=None):
    actor = ACTORS.spawn_actor_from_class(cls, location or unreal.Vector(), rotation or unreal.Rotator())
    assert actor, label
    actor.set_actor_label(label)
    actor.tags = list(actor.tags) + [unreal.Name(OWNER)]
    return actor


def setup_light(tide):
    sun = spawn(unreal.DirectionalLight, 'Journey_Sun', unreal.Vector(0, 0, 15000), unreal.Rotator(-48, -28, 0))
    sun.light_component.set_editor_property('intensity', 4.5 if not tide else 2.5)
    sun.light_component.set_editor_property('light_color', unreal.Color(255, 244, 219) if not tide else unreal.Color(204, 227, 255))
    sun.light_component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    sky = spawn(unreal.SkyLight, 'Journey_SkyLight', unreal.Vector(0, 0, 10000))
    sky.light_component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property('intensity', .8)
    sky.light_component.set_editor_property('real_time_capture', True)
    dome = spawn(unreal.StaticMeshActor, 'Journey_PaintedSky', unreal.Vector(45000, 0, 0))
    dome.static_mesh_component.set_static_mesh(load('/Engine/BasicShapes/Sphere'))
    dome.static_mesh_component.set_material(0, load('/Game/ArtAsset/Environment/PainterlyGrass/Materials/Instances/MI_Pampas_PaintedSky'))
    dome.static_mesh_component.set_collision_profile_name('NoCollision')
    dome.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    dome.static_mesh_component.set_editor_property('cast_shadow', False)
    dome.set_actor_scale3d(unreal.Vector(6000, 6000, 6000))
    post = spawn(unreal.PostProcessVolume, 'Journey_Exposure')
    post.set_editor_property('unbound', True)
    settings = post.get_editor_property('settings')
    for key, value in dict(override_auto_exposure_min_brightness=True, override_auto_exposure_max_brightness=True,
                           auto_exposure_min_brightness=1., auto_exposure_max_brightness=1.,
                           override_auto_exposure_bias=True, auto_exposure_bias=0.,
                           override_bloom_intensity=True, bloom_intensity=.12).items():
        settings.set_editor_property(key, value)
    post.set_editor_property('settings', settings)


def add_director():
    director = spawn(unreal.AscendJourneyDirector, 'Tianqiong_JourneyFlow')
    director.set_editor_property('definition', definition)
    director.set_editor_property('rune_material', load('/Game/Roguelike/Elements/Presentation/M_SkyCityTravelRune'))
    styles = {}
    paths = {
        'CAMP': ('/Game/ArtAsset/Scene/Props/SM_SkyCity_Lantern', (130, 130, 250)),
        'REPAIR': ('/Game/ArtAsset/Scene/Props/SM_SkyCity_Obelisk', (160, 160, 320)),
        'DUNGEON': ('/Game/ArtAsset/Scene/Architecture/SM_SkyCity_TravelDais', (450, 450, 25)),
        'DESCENT': ('/Game/ArtAsset/Scene/Architecture/SM_SkyCity_TravelDais', (520, 520, 28)),
        'RECORD': ('/Game/ArtAsset/Scene/Props/SM_SkyCity_Obelisk', (100, 100, 170)),
        'RETURN': ('/Game/ArtAsset/Scene/Architecture/SM_SkyCity_TravelDais', (450, 450, 25)),
    }
    for name, (path, size) in paths.items():
        style = unreal.AscendJourneyPointAppearance()
        style.set_editor_property('mesh', load(path))
        style.set_editor_property('size', unreal.Vector(*size))
        styles[getattr(unreal.AscendJourneyPointKind, name)] = style
    director.set_editor_property('point_appearances', styles)
    return director


report = dict(status='running', maps=[], definition=definition.get_path_name(), original_maps_preserved=True)
for name, terrain in [('L_Tianqiong', terrains[0]), ('L_MirrorTideEntry', terrains[1])]:
    path = MAPS + '/' + name
    fresh = not LIB.does_asset_exist(path)
    incomplete = not fresh and LIB.get_metadata_tag(load(path), 'JourneyInstalled') != OWNER
    if fresh or incomplete:
        if fresh:
            assert LEVEL.new_level(path, False)
            LIB.set_metadata_tag(EDITOR.get_editor_world(), 'JourneyOwner', OWNER)
        else:
            assert LIB.get_metadata_tag(load(path), 'JourneyOwner') == OWNER, 'Unowned existing map: ' + path
            assert LEVEL.load_level(path)
            for actor in ACTORS.get_all_level_actors():
                if actor.actor_has_tag(OWNER):
                    ACTORS.destroy_actor(actor)
        world = EDITOR.get_editor_world()
        world.get_world_settings().set_editor_property('default_game_mode', mode_class)
        world.get_world_settings().set_editor_property('kill_z', -30000.)
        ground = spawn(unreal.AscendJourneyTerrain, 'Tianqiong_FixedTerrain' if name == 'L_Tianqiong' else 'MirrorTide_EntryVista')
        ground.set_editor_property('definition', terrain)
        assert ground.build_preview()
        setup_light(name != 'L_Tianqiong')
        spawn(unreal.PlayerStart, 'Journey_Start', unreal.Vector(0, 0, 180))
        add_director()
        if name == 'L_Tianqiong':
            for i, element in enumerate(('Wind', 'Thunder', 'Water', 'Fire', 'Earth')):
                cls = unreal.load_class(None, '/Game/Blueprints/Elements/BP_ElementCrystal_' + element + '.BP_ElementCrystal_' + element + '_C')
                point = ground.get_ground_location(unreal.Vector(-500 + i * 250, 650, 0))
                crystal = spawn(cls, 'Journey_' + element + 'Crystal', point + unreal.Vector(0, 0, 100))
        LIB.set_metadata_tag(world, 'JourneyInstalled', OWNER)
        assert LEVEL.save_current_level()
    report['maps'].append(dict(map=path, created=fresh))

side_path = MAPS + '/L_SkyCitySideHall'
if not LIB.does_asset_exist(side_path) or LIB.get_metadata_tag(load(side_path), 'JourneyInstalled') != OWNER:
    if not LIB.does_asset_exist(side_path):
        assert LEVEL.new_level_from_template(side_path, '/Game/Maps/SkyCity/L_SkyCity')
    else:
        assert LIB.get_metadata_tag(load(side_path), 'JourneyOwner') == OWNER
        assert LEVEL.load_level(side_path)
        for actor in ACTORS.get_all_level_actors():
            if isinstance(actor, unreal.AscendJourneyDirector) and actor.actor_has_tag(OWNER):
                ACTORS.destroy_actor(actor)
    world = EDITOR.get_editor_world()
    LIB.set_metadata_tag(world, 'JourneyOwner', OWNER)
    world.get_world_settings().set_editor_property('default_game_mode', mode_class)
    dungeon = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.AscendSkyCityDungeon))
    dungeon.set_editor_property('config', short)
    dungeon.set_editor_property('seed_override', 0)
    dungeon.build_preview()
    add_director()
    LIB.set_metadata_tag(world, 'JourneyInstalled', OWNER)
    assert LEVEL.save_current_level()
report['maps'].append(dict(map=side_path, config=short.get_path_name(), floors=short.get_editor_property('floor_count')))
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
assert LEVEL.load_level(MAPS + '/L_Tianqiong')
report['status'] = 'passed'
report['route_length_cm'] = terrains[0].get_main_path_length()
(ROOT / 'Saved/TianqiongJourneySetup.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('TIANQIONG_JOURNEY_INSTALLED ' + json.dumps(report, ensure_ascii=False))
# Keep fresh installs on the same authored grass, lighting and Wave setup as SkyCity.
import runpy
runpy.run_path(str(ROOT / 'Scripts/SyncTianqiongSkyCityVisuals.py'), run_name='__main__')
