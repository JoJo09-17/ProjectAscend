"""Create one profile per existing character BP, preserving the captured tuning exactly."""
import unreal,json
from pathlib import Path
assert not hasattr(unreal, 'AscendPlayerCharacterProfile'), 'Legacy migration is retired; use the role-specific configuration assets.'

baseline=json.loads(Path(unreal.Paths.project_saved_dir(),'CharacterConfigBefore.json').read_text(encoding='utf-8'))
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
tools=unreal.AssetToolsHelpers.get_asset_tools()
folder='/Game/Characters/Configuration'
unreal.EditorAssetLibrary.make_directory(folder)
report={'blueprints':[],'instances':[]}
profiles={}
def obj(path):return unreal.load_object(None,path) if path and path!='None' else None
def make(name,d):
    path=folder+'/'+name
    p=unreal.load_asset(path)
    if p is None:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.AscendCharacterProfile)
        p=tools.create_asset(name,folder,unreal.AscendCharacterProfile,factory)
    assert isinstance(p,unreal.AscendCharacterProfile)
    for field in ['combat_profile','element_profile','wind_profile','dragon_profile','emissary_profile']:
        p.set_editor_property(field,obj(d.get(field)))
    for field,path in d['actor'].items():p.set_editor_property(field,obj(path))
    tag=unreal.GameplayTag()
    tag.import_text('(TagName="'+d['death_tag']+'")')
    p.set_editor_property('death_ability_tag',tag)
    p.set_editor_property('initial_element',getattr(unreal.AscendElement,d['initial_element']))
    for field,val in d['energy'].items():p.set_editor_property(field,obj(val) if field=='energy_profile' else val)
    for field,val in d['feedback'].items():p.set_editor_property(field,val)
    for field,values in d['impulses'].items():
        impulse=unreal.AscendFeedbackImpulse()
        for key,val in values.items():impulse.set_editor_property(key,val)
        p.set_editor_property(field,impulse)
    for field,val in d['movement'].items():p.set_editor_property(field,val)
    if 'player' in d:
        for field,val in d['player'].items():p.set_editor_property('input_mapping' if field=='imc_default' else field,obj(val) if field=='imc_default' else val)
        p.set_editor_property('player3c_profile',obj(d['player3c_profile']))
        p.set_editor_property('camera_fov',d['camera']['field_of_view'])
        p.set_editor_property('camera_arm_length',d['boom']['target_arm_length'])
        p.set_editor_property('camera_collision',d['boom']['do_collision_test'])
    assert unreal.EditorAssetLibrary.save_loaded_asset(p,False)
    return p

items=sorted(baseline['blueprints'].items(),key=lambda item:(0 if item[0].split('.')[-1] in ['BP_AscendEnemy','BP_AscendPlayerCharacter'] else 1,item[0]))
for path,d in items:
    p=make('DA_Character_'+path.split('.')[-1].removeprefix('BP_'),d)
    bp=unreal.load_asset(path)
    cdo=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    cdo.set_editor_property('character_profile',p)
    assert cdo.apply_character_profile()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    cdo=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    assert cdo.get_editor_property('character_profile')==p
    energy=cdo.get_components_by_class(unreal.AscendEnergyComponent)
    elements=cdo.get_components_by_class(unreal.AscendElementComponent)
    assert len(energy)==1 and len(elements)==1 and energy[0]==elements[0],(path,energy,elements)
    profiles[d['class']]=(p,d)
    report['blueprints'].append({'blueprint':path,'profile':p.get_path_name(),'energy_components':len(energy)})
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
original=editor.get_editor_world().get_path_name().split('.')[0]
for path,actors in baseline['maps'].items():
    assert unreal.EditorLoadingAndSavingUtils.load_map(path)
    current={a.get_name():a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.AscendCharacterBase)}
    for name,d in actors.items():
        assert name in current,(path,name)
        a=current[name];p,base=profiles[d['class']]
        if d!=base:p=make('DA_Instance_'+path.split('/')[-1]+'_'+a.get_actor_label().replace(' ','_'),d)
        a.modify();a.set_editor_property('character_profile',p)
        assert a.apply_character_profile()
        assert len(a.get_components_by_class(unreal.AscendEnergyComponent))==1
        report['instances'].append({'map':path,'actor':name,'profile':p.get_path_name()})
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
assert unreal.EditorLoadingAndSavingUtils.load_map(original)
Path(unreal.Paths.project_saved_dir(),'CharacterConfigMigration.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('CHARACTER_CONFIG_MIGRATED',len(report['blueprints']),len(report['instances']))
