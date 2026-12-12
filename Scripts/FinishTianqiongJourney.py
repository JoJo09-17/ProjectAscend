"""Validate installed chapter assets and leave the official starting world open."""
import json
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
L=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
A=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
E=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert not L.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
rows=[]
for name in ('L_Tianqiong','L_SkyCitySideHall','L_MirrorTideEntry'):
    path='/Game/Maps/Journey/'+name
    assert L.load_level(path),path
    actors=A.get_all_level_actors()
    directors=[a for a in actors if isinstance(a,unreal.AscendJourneyDirector)]
    assert len(directors)==1,path
    definition=directors[0].get_editor_property('definition')
    assert definition.validate() is not None,path
    assert len(definition.get_editor_property('points'))==9
    mode=E.get_editor_world().get_world_settings().get_editor_property('default_game_mode')
    assert mode.get_name()=='BP_JourneyGameMode_C',path
    record=dict(map=path,directors=1,definition=definition.get_path_name())
    terrain=next((a for a in actors if isinstance(a,unreal.AscendJourneyTerrain)),None)
    if terrain:
        assert terrain.get_editor_property('definition').is_valid_definition()
        terrain.modify()
        assert terrain.build_preview()
        assert L.save_current_level()
        sky=next(a for a in actors if a.get_actor_label()=='Journey_PaintedSky')
        assert sky.static_mesh_component.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION
        start=next(a for a in actors if isinstance(a,unreal.PlayerStart))
        assert start.get_actor_location().z-terrain.get_ground_location(start.get_actor_location()).z>=110
        record.update(triangles=terrain.get_terrain_triangle_count(),vegetation=terrain.get_vegetation_instance_count())
    else:
        dungeon=next(a for a in actors if isinstance(a,unreal.AscendSkyCityDungeon))
        config=dungeon.get_editor_property('config')
        assert config.get_name()=='DA_SkyCitySideHall'
        assert config.get_editor_property('floor_count')==1
        assert config.get_editor_property('min_islands_per_floor')==6
        assert config.get_editor_property('max_islands_per_floor')==7
    rows.append(record)
catalog=unreal.load_asset('/Game/Roguelike/DA_BuildCatalog')
builds=list(catalog.get_editor_property('builds'))
assert len(builds)==5 and all(b.is_valid_definition() for b in builds)
assert sum(len(b.get_editor_property('upgrades')) for b in builds)==75
assert unreal.load_asset('/Game/Characters/Enemies/Configuration/DA_Slime').get_editor_property('particle_count')==128
assert L.load_level('/Game/Maps/Journey/L_Tianqiong')
crystals=[a for a in A.get_all_level_actors() if isinstance(a,unreal.AscendElementCrystal)]
assert len(crystals)==5 and len({c.get_editor_property('element') for c in crystals})==5
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report=dict(status='passed',maps=rows,official_start='/Game/Maps/Journey/L_Tianqiong',builds=5,upgrades=75,slime_particles=128,dirty_packages=[])
(ROOT/'Saved/TianqiongJourneyFinalContent.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('TIANQIONG_READY_TO_PLAY')
