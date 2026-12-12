"""Install the eight bow-combat dodge clips, preserving controller-driven capsule travel."""
import json, math
from pathlib import Path
import unreal

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(), 'Run dodge asset setup outside PIE'
assets=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.AscendMeleeEditorLibrary
kit='/Game/ArtAsset/Animations/Archer'
azure='/Game/ArtAsset/Character/AzureDemonGirl/Gameplay'
source_mesh=unreal.load_asset(kit+'/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple')
manny=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
player_mesh=unreal.load_asset(azure+'/Mesh/SK_AzureDemonGirl_Archer')
directions=('B_180','B_L_45','L_90','F_L_45','F_0','F_R_45','R_90','B_R_45')
report={}
def install(originals,src,dst,rig_path,folder,prefix,profile_path,recovery=False):
    rig=unreal.load_asset(rig_path)
    clips=[];montages=[]
    for direction,original in zip(directions,originals):
        name=prefix+('_DodgeToRun_' if recovery else '_DodgeCombat_')+direction
        path=folder+'/'+name
        if not assets.does_asset_exist(path):
            results=unreal.IKRetargetBatchOperation.duplicate_and_retarget([assets.find_asset_data(original.get_path_name())],src,dst,rig,prefix=prefix+'_',include_referenced_assets=False,overwrite_existing_files=False)
            assert len(results)==1 and assets.rename_asset(results[0].get_asset().get_path_name(),path)
            clip=unreal.load_asset(path)
            assert lib.make_locomotion_in_place(clip)
            clip.set_editor_property('enable_root_motion',False)
            clip.set_editor_property('force_root_lock',True)
            clip.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
            assert lib.sync_foot_ik_tracks(clip)
            assert assets.save_loaded_asset(clip)
        clip=unreal.load_asset(path)
        assert clip.get_editor_property('skeleton')==dst.get_editor_property('skeleton')
        clips.append(clip)
        def check_motion():
            valid=True
            centers=[]
            for i in range(17):
                t=min(clip.get_play_length()-.00001,i*clip.get_play_length()/16)
                pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,t,unreal.AnimPoseEvaluationOptions())
                def bone(n):return unreal.AnimPoseExtensions.get_bone_pose(pose,n,unreal.AnimPoseSpaces.WORLD)
                centers.append(bone('pelvis').translation)
                for side in ('l','r'):
                    foot,ik=bone('foot_'+side),bone('ik_foot_'+side)
                    dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
                    if (foot.translation-ik.translation).length()>=1.5 or math.degrees(2*math.acos(min(1,dot)))>=2.5: valid=False
            travel=max(math.hypot(p.x-centers[0].x,p.y-centers[0].y) for p in centers)
            assert travel<3,(name,travel)
            return valid,travel
        valid,travel=check_motion()
        if not valid:
            assert lib.refine_fighter_skill_foot_ik(clip,240)
            assert assets.save_loaded_asset(clip)
            valid,travel=check_motion()
            assert valid,name
        mname='AM_'+name
        if not assets.does_asset_exist(folder+'/'+mname):
            factory=unreal.AnimMontageFactory()
            factory.set_editor_property('source_animation',clip)
            factory.set_editor_property('target_skeleton',dst.get_editor_property('skeleton'))
            m=tools.create_asset(mname,folder,unreal.AnimMontage,factory)
            assert lib.set_montage_slot(m,'RangedSlot') and assets.save_loaded_asset(m)
        montages.append(unreal.load_asset(folder+'/'+mname))
        report[name]=travel
    p=unreal.load_asset(profile_path)
    d=p.dodge
    if recovery:
        d.set_editor_property('move_recovery',montages)
        d.set_editor_property('recovery_play_rate',1.30)
    else:
        d.directional=montages
    d.play_rate=1.80
    d.blend_in_time=.095
    # Reach the authored landing phase (~0.84 animation seconds) over 3.90 m.
    d.duration=.84/d.play_rate
    d.speed=390/d.duration
    p.modify()
    p.set_editor_property('dodge',d)
    assert assets.save_loaded_asset(p,False)
    return clips
originals=[unreal.load_asset(kit+'/Animation/Sequence/06_Dodge/02_Dodge_Combat/AS_Dodge_Combat_'+d+'_Seq') for d in directions]
middle=install(originals,source_mesh,manny,'/Game/Combat/Ranged/Rigs/RTG_Archer_Manny','/Game/Combat/Ranged/Locomotion/Dodge','Archer','/Game/Combat/Melee/Profiles/DA_Archer_Manny')
install(middle,manny,player_mesh,azure+'/Rigs/RTG_Manny_AzureDemonGirl',azure+'/Animations/Dodge','AzureDemonGirl_Archer',azure+'/Configuration/DA_Archer_AzureDemonGirl')
exits=[unreal.load_asset(kit+'/Animation/Sequence/06_Dodge/06_Dodge_Combat_to_Run/AS_Dodge_Combat_to_Run_'+d+'_Seq') for d in directions]
middle=install(exits,source_mesh,manny,'/Game/Combat/Ranged/Rigs/RTG_Archer_Manny','/Game/Combat/Ranged/Locomotion/Dodge','Archer','/Game/Combat/Melee/Profiles/DA_Archer_Manny',True)
install(middle,manny,player_mesh,azure+'/Rigs/RTG_Manny_AzureDemonGirl',azure+'/Animations/Dodge','AzureDemonGirl_Archer',azure+'/Configuration/DA_Archer_AzureDemonGirl',True)
Path(unreal.Paths.project_saved_dir(),'ArcherDodgeMotion.json').write_text(json.dumps(report,indent=2))
print('ARCHER_DODGE_READY',len(report),max(report.values()))
