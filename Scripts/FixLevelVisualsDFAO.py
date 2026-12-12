"""Disable artifact-prone SkyLight DFAO through the shared Day/Night presets.
Leaves direct-light shadows, colors, intensity, fog and post-process unchanged.
Run in the editor through Scripts/RunEditorPython.py.
"""
import unreal,json,shutil,datetime
from pathlib import Path

root=Path(unreal.Paths.project_dir()).resolve()
folder=root/'Saved/LevelVisualsDFAO'
folder.mkdir(parents=True,exist_ok=True)
snapshot=json.loads((root/'Scripts/DevelopmentNightLighting.json').read_text(encoding='utf8'))
fields={'DirectionalLightComponent':'directional_light','SkyLightComponent':'sky_light','ExponentialHeightFogComponent':'height_fog','PostProcessComponent':'post_process'}
skip={'absolute_location','absolute_rotation','absolute_scale','asset_user_data','asset_user_data_editor_only','auto_activate','can_ever_affect_navigation','component_tags','detail_mode','editable_when_inherited','is_editor_only','mobility','primary_component_tick','replicate_using_registered_sub_object_list','replicates','should_update_physics_volume','use_attach_parent_bound'}
def encode(value,schema):
    if isinstance(schema,dict):
        if 'enum' in schema:return {'enum':schema['enum'],'value':value.value}
        if 'asset' in schema:return {'asset':value.get_path_name() if value else None}
        return {k:encode(value.get_editor_property(k),v) for k,v in schema['properties'].items()}
    if isinstance(schema,list):return [encode(v,s) for v,s in zip(value,schema)]
    return value
def capture(preset):
    return {r['class']:{k:encode(preset.get_editor_property(fields[r['class']]).get_editor_property(k),v) for k,v in r['properties'].items() if k not in skip} for r in snapshot}
changes=[]
for name in ['DA_Lighting_Day','DA_Lighting_Night']:
    preset=unreal.load_asset('/Game/LevelPrototyping/Blueprints/'+name);assert preset
    before=capture(preset)
    backup=folder/(name+'.before.uasset')
    if not backup.exists():shutil.copy2(root/'Content/LevelPrototyping/Blueprints'/(name+'.uasset'),backup)
    before_path=folder/(name+'.before.json')
    if not before_path.exists():before_path.write_text(json.dumps(before,indent=2),encoding='utf8')
    preset.modify()
    preset.get_editor_property('sky_light').set_editor_property('cast_shadows',False)
    after=capture(preset)
    expected=json.loads(json.dumps(before));expected['SkyLightComponent']['cast_shadows']=False
    assert after==expected,'Unexpected lighting change: '+name
    assert unreal.EditorAssetLibrary.save_loaded_asset(preset,False)
    changes.append({'asset':preset.get_path_name(),'before_sky_cast_shadows':before['SkyLightComponent']['cast_shadows'],'after_sky_cast_shadows':False,'other_properties_unchanged':True})
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
instances=[]
for actor in actors.get_all_level_actors():
    if not isinstance(actor,unreal.AscendLevelVisuals):continue
    old=actor.get_editor_property('time_index')
    for index in [0,1,old]:
        assert actor.set_time_index(index)
        sky=actor.get_component_by_class(unreal.SkyLightComponent)
        sun=actor.get_component_by_class(unreal.DirectionalLightComponent)
        assert not sky.get_editor_property('cast_shadows')
        assert sun.get_editor_property('cast_shadows')==actor.da_list[index].directional_light.get_editor_property('cast_shadows')
    instances.append({'actor':actor.get_actor_label(),'time_index_restored':old})
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
report={'passed':True,'changes':changes,'instances':instances,'global_dfao_enabled':unreal.SystemLibrary.get_console_variable_int_value('r.DistanceFieldAO'),'scope':'SkyLight shadow flag in shared lighting DAs; no global cvar, direct sunlight, fog, exposure or post-process changes.'}
(folder/'fix-report.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('LEVEL_VISUALS_DFAO_FIXED',json.dumps(report))
