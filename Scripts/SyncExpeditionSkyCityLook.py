"""Apply the authored SkyCity lighting rig and shared meadow assets to both expedition levels."""
import json
import random
from pathlib import Path
import unreal as u

levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
lib=u.EditorAssetLibrary
assert not levels.is_in_play_in_editor()
base='/Game/Expedition'
cfg=u.load_asset('/Game/SkyCity/DA_SkyCity')
template=u.load_asset('/Game/Journey/Tianqiong/DA_TianqiongTerrain')
maps=[base+'/Maps/L_SkyHarbor',base+'/Maps/L_TianqiongExpedition']
rig=['SkyCity_LevelVisuals','SkyCity_UltraStylizedGrass_Sky','SkyCity_MeadowBreeze','SkyCity_MeadowWave','SkyCity_WindField']
summary={}
for dungeon,path in enumerate(maps):
    assert levels.load_level(path)
    world=editor.get_editor_world()
    srcworld=u.load_asset('/Game/Maps/SkyCity/L_SkyCity')
    source={a.get_actor_label():a for a in u.GameplayStatics.get_all_actors_of_class(srcworld,u.Actor)}
    level_actors=actors.get_all_level_actors()
    for a in level_actors:
        name=a.get_actor_label()
        if a.actor_has_tag('ExpeditionSkyCityLook') or (str(a.get_folder_path())=='First Expedition' and (name in ['日光','天光','天空','主城石台','天穹庭草台','天穹庭岩层','浮城岩基'] or name.startswith(('庭院树','风庭树林','主街铺装')))):
            assert actors.destroy_actor(a)
    def own(a):
        a.tags=list(a.tags)+['ExpeditionSkyCityLook'];a.set_folder_path('Expedition/SkyCity Environment')
        return a
    for label in rig:
        a=own(actors.duplicate_actors([source[label]],world,u.Vector())[0]);a.set_actor_label('Expedition_'+label)
        if isinstance(a,u.AscendLevelVisuals):
            assert a.apply_lighting() and list(a.da_list)==list(source[label].da_list) and a.time_index==source[label].time_index
            if dungeon:assert a.set_time_index(list(a.da_list).index(u.load_asset('/Game/LevelPrototyping/Blueprints/DA_Lighting_Night')))
    target=base+'/Art/DA_'+('Valley' if dungeon else 'Harbor')+'Meadow'
    definition=u.load_asset(target) if lib.does_asset_exist(target) else lib.duplicate_asset(template.get_path_name().split('.')[0],target)
    patch=u.AscendJourneyLandPatch();patch.patch_id='Expedition';patch.center=u.Vector2D(2500 if dungeon else 650,0);patch.half_size=u.Vector2D(6000 if dungeon else 2600,3100 if dungeon else 1800);patch.relief=95 if dungeon else 40
    pts=[(-300,0),(850,20),(1650,-140),(2550,-130),(3750,-280),(4300,-530),(6150,880)] if dungeon else [(-400,0),(400,0),(1250,0),(2160,0)]
    props=dict(main_path=[u.Vector(x,y,0) for x,y in pts],main_path_width=350,land_patches=[patch],branches=[],bridges=[],use_basin_landscape=False,generate_architecture=False,tree_budget=0,rock_budget=0,grass_budget=34000 if dungeon else 12000,full_terrain_grass_coverage=True,grid_spacing=200,sky_city_visual_source=cfg,descent_well_center=u.Vector2D(19000,19000))
    for k,v in props.items():definition.set_editor_property(k,v)
    pal=definition.palette;pal.platform_mesh=None;pal.lamp_mesh=None;pal.ground_material=cfg.ground_material;pal.cliff_material=cfg.cliff_material;pal.tree_mesh=cfg.tree_meshes[0];pal.grass_mesh=cfg.grass_meshes[0]
    definition.set_editor_property('palette',pal)
    assert definition.is_valid_definition()
    assert lib.save_loaded_asset(definition,False)
    t=own(actors.spawn_actor_from_class(u.AscendJourneyTerrain,u.Vector()));t.set_actor_label('Expedition_Meadow')
    t.set_editor_property('definition',definition);assert t.build_preview()
    gen=random.Random(1978)
    sites=[(-670,-660),(-570,620),(1320,1250),(2060,-890),(-1150,225),(1080,1200),(1790,1080)]
    if dungeon:sites=[(gen.uniform(-1600,6700),gen.choice([-1,1])*gen.uniform(1300,2390)) for i in range(42)]
    for i,(x,y) in enumerate(sites):
        ground=t.find_ground_location(u.Vector(x,y,0))
        if ground is None:continue
        mesh=cfg.tree_meshes[i%len(cfg.tree_meshes)]
        a=own(actors.spawn_actor_from_class(u.StaticMeshActor,ground,u.Rotator(yaw=gen.randrange(360))))
        a.set_actor_label('Expedition_'+mesh.get_name())
        a.static_mesh_component.set_static_mesh(mesh)
        scale=gen.uniform(460,890)/max(1,2*mesh.get_bounds().box_extent.z)
        a.set_actor_scale3d(u.Vector(scale,scale,scale))
        a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    for a in actors.get_all_level_actors():
        if a.actor_has_tag('ExpeditionSkyCityLook') and isinstance(a,u.AscendWindFieldActor):a.field.discover_material_consumers()
    assert levels.save_current_level()
    summary[path]=dict(lighting=rig,ground=cfg.ground_material.get_path_name(),trees=[v.get_name() for v in cfg.tree_meshes],grass=[v.get_name() for v in cfg.grass_meshes],instances=t.get_vegetation_instance_count(),triangles=t.get_terrain_triangle_count())
assert levels.load_level(maps[0])
Path(u.Paths.project_saved_dir(),'ExpeditionSkyCityLook.json').write_text(json.dumps(summary,indent=2),encoding='utf8')

