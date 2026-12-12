"""Bind both Echoes maps to DevelopmentMap's shared LevelVisuals lighting DAs."""
import unreal,json,math
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
lib=unreal.EditorAssetLibrary
assert not levels.is_in_play_in_editor()
assert levels.load_level('/Game/Maps/DevelopmentMap')
sources=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendLevelVisuals)]
assert len(sources)==1
source=sources[0]
pose=source.get_actor_transform()
binding={'reference_map':'/Game/Maps/DevelopmentMap','class':source.get_class().get_path_name(),
         'time_index':source.time_index,'presets':[p.get_path_name() for p in source.da_list],
         'location':[pose.translation.x,pose.translation.y,pose.translation.z],
         'rotation':{'pitch':source.get_actor_rotation().pitch,'yaw':source.get_actor_rotation().yaw,'roll':source.get_actor_rotation().roll},
         'scale':[pose.scale3d.x,pose.scale3d.y,pose.scale3d.z]}
snapshot=json.loads((root/'Scripts/DevelopmentNightLighting.json').read_text())
skip={'absolute_location','absolute_rotation','absolute_scale','asset_user_data','asset_user_data_editor_only','auto_activate','can_ever_affect_navigation','component_tags','detail_mode','editable_when_inherited','is_editor_only','mobility','primary_component_tick','replicate_using_registered_sub_object_list','replicates','should_update_physics_volume','use_attach_parent_bound'}
def capture(v,s):
    if isinstance(s,dict):
        if 'enum' in s:return {'enum':s['enum'],'value':v.value}
        if 'asset' in s:return {'asset':v.get_path_name() if v else None}
        return {k:capture(v.get_editor_property(k),x) for k,x in s['properties'].items()}
    if isinstance(s,list):return [capture(x,s[i]) for i,x in enumerate(v)]
    return v
expected={}
for row in snapshot:
    c=source.get_component_by_class(getattr(unreal,row['class']));assert c
    expected[row['class']]={k:capture(c.get_editor_property(k),v) for k,v in row['properties'].items() if k not in skip}
def check(a,b,path):
    if isinstance(b,dict):
        assert a.keys()==b.keys(),path
        for k in b:check(a[k],b[k],path+'.'+k)
    elif isinstance(b,list):
        assert len(a)==len(b),path
        for i in range(len(b)):check(a[i],b[i],path+'.'+str(i))
    elif isinstance(b,float):assert math.isclose(a,b,rel_tol=1e-5,abs_tol=1e-5),(path,a,b)
    else:assert a==b,(path,a,b)
(root/'ThirdPartyAssets/EchoesDemo/Scenes/ProjectLightingBinding.json').write_text(json.dumps(binding,indent=2))
results=[]
preview={'Preview_Sun','Preview_Sky','Preview_Fill','Preview_Atmosphere','Preview_Exposure'}
for name in ('L_Echoes_Forest_Prologue_02','L_Echoes_AssetShowcase'):
    path='/Game/ArtAsset/EchoesDemo/Maps/'+name;assert levels.load_level(path)
    world=editor.get_editor_world()
    assert lib.get_metadata_tag(world,'EchoesMapOwner')=='EchoesMaps_v1'
    removed=[]
    for a in actors.get_all_level_actors():
        if a.get_actor_label() in preview:
            assert unreal.Name('EchoesMaps_v1') in a.tags
            removed.append(a.get_actor_label());assert actors.destroy_actor(a)
    existing=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendLevelVisuals)]
    assert len(existing)<=1
    a=existing[0] if existing else actors.spawn_actor_from_class(unreal.load_class(None,binding['class']),unreal.Vector(*binding['location']),unreal.Rotator(**binding['rotation']))
    a.set_actor_label('Project_LevelVisuals');a.set_folder_path('Setup/Lighting')
    a.tags=[unreal.Name('EchoesMaps_v1')]
    a.set_actor_scale3d(unreal.Vector(*binding['scale']))
    a.set_editor_property('da_list',[unreal.load_asset(p) for p in binding['presets']])
    assert a.set_time_index(binding['time_index'])
    checks=0
    for row in snapshot:
        c=a.get_component_by_class(getattr(unreal,row['class']));assert c
        for key,schema in row['properties'].items():
            if key in skip:continue
            check(capture(c.get_editor_property(key),schema),expected[row['class']][key],row['class']+'.'+key);checks+=1
    assert not any(x.get_actor_label() in preview for x in actors.get_all_level_actors())
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,path)
    assert levels.load_level(path)
    a=next(x for x in actors.get_all_level_actors() if isinstance(x,unreal.AscendLevelVisuals))
    assert a.time_index==binding['time_index']
    assert [p.get_path_name() for p in a.da_list]==binding['presets']
    result={'map':path,'removed_preview_actors':removed,'component_properties_matched':checks,'time_index':a.time_index,'active_preset':a.da_list[a.time_index].get_path_name(),'reopened':True}
    results.append(result)
    report_path=out/(name+'.json');report=json.loads(report_path.read_text())
    report.setdefault('presentation',{})['lighting']='Shared ProjectAscend LevelVisuals and lighting DAs; matches DevelopmentMap TimeIndex '+str(a.time_index)
    report['actor_count']=len(actors.get_all_level_actors());report['project_lighting']=result
    report_path.write_text(json.dumps(report,indent=2))
(out/'project_lighting_validation.json').write_text(json.dumps({'binding':binding,'maps':results,'passed':True},indent=2))
print('ECHOES_PROJECT_LIGHTING_MATCHED',json.dumps(results))
