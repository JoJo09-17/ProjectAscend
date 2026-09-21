"""Generate sword locomotion on project Manny and assign the Saber profile."""
import unreal,json
from pathlib import Path
root='/Game/Combat/Melee/Locomotion'
source_root='/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2'
source=unreal.load_asset('/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequins/Character/Meshes/SKM_Manny')
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
retargeter=unreal.load_asset('/Game/Combat/Melee/Rigs/RTG_Sword_Manny')
tools=unreal.AssetToolsHelpers.get_asset_tools()
directions=[(6,'B_180'),(7,'B_L_45'),(4,'F_L_90'),(2,'F_L_45'),(1,'F_0'),(3,'F_R_45'),(5,'F_R_90'),(8,'B_R_45'),(6,'B_180')]
paths=[source_root+'/01_Idle/Idle_Combat_Seq']
for folder,kind in [('03_Walk/02_Walk_Combat','Walk'),('04_Run/02_Run_Combat','Run')]:
    paths += [f'{source_root}/{folder}/{index:02d}_{kind}_Combat_{direction}/{kind}_Combat_Loop_{direction}_Seq' for index,direction in directions]
sequences={}
report={'sequences':[]}
for path in dict.fromkeys(paths):
    original=unreal.load_asset(path); assert original,path
    destination=root+'/Manny/Saber_'+original.get_name()
    sequence=unreal.load_asset(destination)
    if not sequence:
        results=unreal.IKRetargetBatchOperation.duplicate_and_retarget([unreal.EditorAssetLibrary.find_asset_data(path)],source,target,retargeter,prefix='Saber_',include_referenced_assets=False,overwrite_existing_files=False)
        assert len(results)==1
        sequence=results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(),destination)
    assert sequence.get_editor_property('skeleton')==target.get_editor_property('skeleton')
    sequence.set_editor_property('enable_root_motion',False)
    sequence.set_editor_property('force_root_lock',True)
    sequence.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence,only_if_is_dirty=False)
    sequences[path]=sequence
    report['sequences'].append({'source':path,'target':sequence.get_path_name(),'length':sequence.get_play_length()})
idle=sequences[paths[0]]
walk=[sequences[path] for path in paths[1:10]]
run=[sequences[path] for path in paths[10:19]]
blend=unreal.load_asset(root+'/BS_Saber_WalkRun')
if not blend:
    factory=unreal.BlendSpaceFactoryNew()
    factory.set_editor_property('target_skeleton',target.get_editor_property('skeleton'))
    factory.set_editor_property('preview_skeletal_mesh',target)
    blend=tools.create_asset('BS_Saber_WalkRun',root,unreal.BlendSpace,factory)
assert unreal.AscendMeleeEditorLibrary.build_saber_blend_space(blend,idle,walk,run)
assert unreal.EditorAssetLibrary.save_loaded_asset(blend)
bp_path=root+'/ABP_Saber_Manny'
bp=unreal.load_asset(bp_path) or unreal.EditorAssetLibrary.duplicate_asset('/Game/Characters/Mannequins/Animations/ABP_Manny',bp_path)
assert unreal.AscendMeleeEditorLibrary.configure_saber_locomotion(bp,blend,idle)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
profile.set_editor_property('locomotion_anim_class',unreal.EditorAssetLibrary.load_blueprint_class(bp_path))
assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
report.update({'blueprint':bp_path,'blendspace':blend.get_path_name(),'status':'complete'})
Path(unreal.Paths.project_saved_dir(),'SaberLocomotionSetup.json').write_text(json.dumps(report,indent=2))
unreal.log('SABER_LOCOMOTION_CONFIGURED')
