"""Duplicate only animation dependencies for each role and retain authored gameplay timing."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());assets=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary
roles=json.loads((globals().get('report_dir', root/'Saved')/'FantasyRoleRigs.json').read_text())
source=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
registry=unreal.AssetRegistryHelpers.get_asset_registry()
dep_options=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,
 include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False)
reports=[]
for role in roles:
    profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_'+role['role']+'_Manny')
    anim_class=profile.get_editor_property('locomotion_anim_class')
    abp_path=anim_class.get_path_name().split('.')[0]
    queue=[profile.get_path_name().split('.')[0],abp_path];seen=set();originals={};data_assets={}
    while queue:
        path=queue.pop()
        if path in seen:continue
        seen.add(path)
        asset=unreal.load_asset(path)
        if not asset:continue
        if isinstance(asset,(unreal.AnimationAsset,unreal.AnimBlueprint)):
            originals[path]=asset
        elif isinstance(asset,(unreal.AscendMeleeProfile,unreal.AscendFighterSkillProfile)):
            data_assets[path]=asset
        else:continue
        queue.extend(str(p) for p in registry.get_dependencies(path,dep_options))
    prefix=role['name']+'_'
    folder=role['folder']+'/Animations'
    remap={}
    already=True
    for path,obj in originals.items():
        dest=folder+'/'+prefix+obj.get_name()
        if not lib.does_asset_exist(dest):already=False
        remap[path]=dest
    if not already:
        results=unreal.IKRetargetBatchOperation.duplicate_and_retarget(
          [lib.find_asset_data(p) for p in originals],source,unreal.load_asset(role['mesh']),unreal.load_asset(role['retargeter']),
          prefix=prefix,include_referenced_assets=True,overwrite_existing_files=False)
        assert results
        produced={d.get_asset().get_name():d.get_asset() for d in results}
        for d in registry.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine','AnimBlueprint'),True):
            if str(d.asset_name).startswith(prefix):
                bp=d.get_asset();produced[bp.get_name()]=bp
                print('RETARGET_BLUEPRINT',bp.get_path_name())
        for path,original in originals.items():
            name=prefix+original.get_name()
            obj=produced.get(name)
            assert obj,(name,list(produced))
            if obj.get_path_name().split('.')[0]!=remap[path]:assert lib.rename_asset(obj.get_path_name(),remap[path])
    target_mesh=unreal.load_asset(role['mesh']);target_skeleton=target_mesh.get_editor_property('skeleton')
    # Explicitly resave every output after renames so all cross-asset references persist.
    for path,dest in remap.items():
        obj=unreal.load_asset(dest)
        if isinstance(obj,unreal.AnimSequence):
            original=originals[path]
            for prop in ['enable_root_motion','force_root_lock','root_motion_root_lock','rate_scale']:
                obj.set_editor_property(prop,original.get_editor_property(prop))
            assert abs(obj.get_play_length()-original.get_play_length())<.002,(path,obj.get_play_length(),original.get_play_length())
            assert unreal.AscendMeleeEditorLibrary.restore_authored_root_motion(obj,original),dest
            if role['role']=='Archer':
                if '/Locomotion/' in path:
                    assert unreal.AscendMeleeEditorLibrary.make_locomotion_in_place(obj),dest
                assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(obj),dest
        if isinstance(obj,unreal.AnimationAsset):assert obj.get_editor_property('skeleton')==target_skeleton,dest
        assert lib.save_loaded_asset(obj,False),dest
    report=dict(role,source_profile=profile.get_path_name(),source_abp=abp_path,animation_remap=remap,
                data_assets=list(data_assets))
    reports.append(report)
    (globals().get('report_dir', root/'Saved')/'FantasyRoleAnimationMap.json').write_text(json.dumps(reports,indent=2))
    print('FANTASY_RETARGETED',role['name'],len(remap))
