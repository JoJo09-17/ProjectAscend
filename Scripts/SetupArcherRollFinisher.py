"""Build grounded fourth-shot windup and extract the finisher roll onto the capsule root."""
import math
import unreal

ea=unreal.EditorAssetLibrary
al=unreal.AnimationLibrary
lib=unreal.AscendMeleeEditorLibrary
opts=unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('incorporate_root_motion_into_pose',True)
actors=[
    ('/Game/Combat/Melee/Profiles/DA_Archer_Manny','/Game/Combat/Ranged/Manny/BowCharge','/Game/Combat/Ranged/Manny/Manny_Archer_AS_Combo_Attack_05_04_Seq',''),
    ('/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Configuration/DA_Archer_AzureDemonGirl','/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Animations','/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Animations/AzureDemonGirl_Manny_Archer_AS_Combo_Attack_05_04_Seq','AzureDemonGirl_')]
def make_sequence(src,folder,name,frames,roll):
    dst=folder+'/'+name
    if ea.does_asset_exist(dst):return unreal.load_asset(dst)
    seq=ea.duplicate_asset(src.get_path_name(),dst)
    poses=[unreal.AnimPoseExtensions.get_anim_pose_at_time(src,min(f/60,src.get_play_length()-.00001),opts) for f in frames]
    def key(p,b,space=unreal.AnimPoseSpaces.LOCAL):
        return unreal.AnimPoseExtensions.get_bone_pose(p,b,space)
    hips=[key(p,'pelvis',unreal.AnimPoseSpaces.WORLD).translation for p in poses]
    ctl=seq.controller
    ctl.open_bracket('Rebase finisher at feet',False)
    try:
        ctl.set_number_of_frames(unreal.FrameNumber(len(frames)-1),False)
        for bone in al.get_animation_track_names(src):
            keys=[key(p,bone) for p in poses]
            if str(bone)=='root':
                for k,hip in zip(keys,hips):
                    d=hip-hips[0]
                    k.translation=unreal.Vector(d.x,d.y,0) if roll else unreal.Vector()
            if str(bone)=='pelvis':
                for k in keys:k.translation=unreal.Vector(0,0,k.translation.z)
            assert ctl.set_bone_track_keys(bone,[k.translation for k in keys],[k.rotation for k in keys],[k.scale3d for k in keys],False)
    finally:ctl.close_bracket(False)
    al.remove_all_animation_notify_tracks(seq)
    seq.set_editor_property('enable_root_motion',True)
    seq.set_editor_property('force_root_lock',True)
    seq.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    assert lib.sync_foot_ik_tracks(seq)
    assert ea.save_loaded_asset(seq)
    return seq

def montage(folder,name,clip,loop=None):
    if ea.does_asset_exist(folder+'/'+name): return unreal.load_asset(folder+'/'+name)
    factory=unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation',clip)
    factory.set_editor_property('target_skeleton',clip.get_editor_property('skeleton'))
    m=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,unreal.AnimMontage,factory)
    assert lib.set_montage_slot(m,'RangedSlot')
    if loop:assert lib.configure_bow_draw_loop(m,loop)
    else:assert lib.set_ranged_timing(m,.1,1.05,clip.get_play_length()-.09,.1)
    assert ea.save_loaded_asset(m)
    return m

for profile_path,folder,original,prefix in actors:
    if prefix and not ea.does_asset_exist(profile_path):
        continue  # First-time setup retargets the completed Manny kit afterwards.
    profile=unreal.load_asset(profile_path)
    src=unreal.load_asset(original)
    def build(name,source,frames,roll=False):
        return make_sequence(source,folder,prefix+'AS_BowRoll_'+name,frames,roll)
    def prev(name):
        return unreal.load_asset(folder+'/'+prefix+'AS_FinisherCharge_'+name)
    draw=build('Draw',prev('Draw'),range(al.get_num_frames(prev('Draw'))+1))
    # The source settles over four frames. Looping those keys at full speed
    # ping-ponged the bow hand 7.5 times/second. Ease into each end of one breath.
    half_cycle=al.get_num_frames(prev('Hold'))/2
    hold=build('HoldSteady',prev('Hold'),[half_cycle*(1-math.cos(2*math.pi*i/96))/2 for i in range(97)])
    roll=build('Release',src,range(56,al.get_num_frames(src)+1),True)
    for clip in (draw,hold,roll):
        r=al.extract_root_track_transform(clip,0).translation
        assert r.length()<.1,(clip,r)
        delta=al.extract_root_track_transform(clip,clip.get_play_length()).translation
        assert (delta.length()>200 if clip==roll else delta.length()<.1),(clip,delta)
        for n in range(9):
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,clip.get_play_length()*n/8,opts)
            def pos(name):return unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD).translation
            off=pos('pelvis')-pos('root')
            assert abs(off.x)<1 and abs(off.y)<1,(clip,off)
            for side in ('l','r'):
                foot,ik=[unreal.AnimPoseExtensions.get_bone_pose(pose,b+side,unreal.AnimPoseSpaces.WORLD) for b in ('foot_','ik_foot_')]
                dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
                assert (ik.translation-foot.translation).length()<1.5 and math.degrees(2*math.acos(min(1,dot)))<2.5
    profile.set_editor_property('bow_draw_montage',montage(folder,prefix+'AM_BowRoll_DrawSteady',draw,hold))
    profile.set_editor_property('bow_release_montage',montage(folder,prefix+'AM_BowRoll_Release',roll))
    assert ea.save_loaded_asset(profile)
print('BOW_ROLL_READY')
