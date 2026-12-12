import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());lib=unreal.EditorAssetLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'End PIE before applying player defaults'
verified=json.loads((root/'Saved/FantasyRoleAssetVerification.json').read_text());assert verified['status']=='complete'
roles=json.loads((root/'Saved/FantasyRoleConfiguration.json').read_text())
backup=root/'Saved/FantasyRoleOriginals';backup.mkdir(exist_ok=True)
baseline=[]
for role in roles:
    path='/Game/Blueprints/'+('BP_AscendPlayerCharacter' if role['role']=='Saber' else 'BP_AscendFighter')
    bp=unreal.load_asset(path);cdo=unreal.get_default_object(bp.generated_class());component=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    player=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_'+role['role'])
    target=unreal.load_asset(role['mesh']);profile=unreal.load_asset(role['profile']);anim=profile.get_editor_property('locomotion_anim_class')
    assert target and profile and anim
    baseline.append({'role':role['role'],'blueprint':path,'old_mesh':component.get_editor_property('skeletal_mesh_asset').get_path_name(),
      'old_anim_class':component.get_editor_property('anim_class').get_path_name(),'old_combat_profile':player.get_editor_property('combat_profile').get_path_name(),
      'new_mesh':target.get_path_name(),'new_profile':profile.get_path_name(),'new_anim_class':anim.get_path_name()})
    for asset in [bp,player]:
        source=root/'Content'/(asset.get_path_name().split('.')[0].removeprefix('/Game/')+'.uasset')
        dest=backup/source.name
        if not dest.exists():
            assert lib.save_loaded_asset(asset,False)
            shutil.copy2(source,dest)
    bp.modify();cdo.modify();component.modify();player.modify()
    player.set_editor_property('combat_profile',profile)
    component.set_editor_property('skeletal_mesh_asset',target)
    component.set_editor_property('override_materials',[])
    component.set_editor_property('animation_mode',unreal.AnimationMode.ANIMATION_BLUEPRINT)
    component.set_editor_property('anim_class',anim)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    check=unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.SkeletalMeshComponent)
    assert check.get_editor_property('skeletal_mesh_asset')==target,path
    assert check.get_editor_property('anim_class')==anim,path
    assert lib.save_loaded_asset(player,False);assert lib.save_loaded_asset(bp,False)
    print('FANTASY_ROLE_APPLIED',role['role'],target.get_path_name())
baseline_path=backup/'baseline.json'
if not baseline_path.exists():baseline_path.write_text(json.dumps(baseline,indent=2))
(root/'Saved/FantasyRoleApplied.json').write_text(json.dumps(baseline,indent=2))

