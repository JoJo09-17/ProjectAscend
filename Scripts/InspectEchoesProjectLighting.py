import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps';out.mkdir(exist_ok=True)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert not levels.is_in_play_in_editor(),'Stop PIE before changing maps'
current=editor.get_editor_world().get_path_name().split('.')[0]
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
assert levels.load_level('/Game/Maps/DevelopmentMap')
rows=[]
for a in actors.get_all_level_actors():
    components=a.get_components_by_class(unreal.ActorComponent)
    relevant=isinstance(a,unreal.AscendLevelVisuals) or any(isinstance(c,(unreal.LightComponent,unreal.PostProcessComponent,unreal.SkyAtmosphereComponent,unreal.ExponentialHeightFogComponent,unreal.VolumetricCloudComponent)) for c in components) or isinstance(a,unreal.PostProcessVolume)
    if not relevant:continue
    row={'label':a.get_actor_label(),'class':a.get_class().get_path_name(),'location':str(a.get_actor_location()),'rotation':str(a.get_actor_rotation()),'scale':str(a.get_actor_scale3d()),'components':[]}
    if isinstance(a,unreal.AscendLevelVisuals):
        row['time_index']=a.time_index;row['presets']=[x.get_path_name() if x else None for x in a.da_list]
    for c in components:
        d={'name':c.get_name(),'class':c.get_class().get_name()}
        for k in ('intensity','source_type','cubemap','relative_rotation','relative_location','visible','unbound','settings'):
            try:d[k]=str(c.get_editor_property(k))
            except:pass
        row['components'].append(d)
    rows.append(row)
result={'previous_map':current,'reference_map':'/Game/Maps/DevelopmentMap','actors':rows}
(out/'project_lighting_reference.json').write_text(json.dumps(result,indent=2))
print(json.dumps(result,indent=2))
