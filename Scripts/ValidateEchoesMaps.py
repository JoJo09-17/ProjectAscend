"""Reopen both saved maps and check their recovered content and preview setup."""
import unreal,json,sys,math
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report={'maps':[],'errors':[]}
for name in ('L_Echoes_Forest_Prologue_02','L_Echoes_AssetShowcase'):
    path='/Game/ArtAsset/EchoesDemo/Maps/'+name
    assert levels.load_level(path)
    world=editor.get_editor_world();items=actors.get_all_level_actors()
    built=json.loads((out/(name+'.json')).read_text())
    by_name={a.get_name():a for a in items}
    records=built.get('placed',built.get('exhibits'))
    for row in records:
        assert row['actor'] in by_name,row
        a=by_name[row['actor']]
        if isinstance(a,unreal.StaticMeshActor):
            comp=a.static_mesh_component;assert comp.static_mesh
            assert comp.get_num_materials()>0
            for i in range(comp.get_num_materials()):assert comp.get_material(i),(a.get_actor_label(),i)
    ambient=[a for a in items if isinstance(a,unreal.AmbientSound)]
    for a in ambient:
        c=a.audio_component;assert c.sound
        assert c.sound.get_editor_property('looping')
        assert c.get_editor_property('auto_activate')
        assert c.get_editor_property('override_attenuation')
        settings=c.get_editor_property('attenuation_overrides')
        assert settings.get_editor_property('attenuate')
        assert abs(settings.get_editor_property('falloff_distance')-160)<.01
    assert any(isinstance(a,unreal.PlayerStart) for a in items)
    assert world.get_world_settings().get_editor_property('default_game_mode')==unreal.GameModeBase.static_class()
    if 'Forest' in name:
        terrain=by_name[built['terrain']['actor']].static_mesh_component.static_mesh
        assert terrain.get_num_vertices(0)==263169
        assert terrain.get_num_triangles(0)==524288
        assert len(records)==1698
    else:assert len(records)==54 and len(ambient)==8
    report['maps'].append({'map':path,'actors':len(items),'verified_records':len(records),'audio_stations':len(ambient),'reopened_from_disk':True})
assert levels.load_level('/Game/ArtAsset/EchoesDemo/Maps/L_Echoes_AssetShowcase')
(out/'validation.json').write_text(json.dumps(report,indent=2))
unreal.log('ECHOES_MAP_VALIDATION_PASSED')
