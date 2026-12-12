"""Derive the player's charged shot from the grounded draw of light finisher 05_04."""
import math
import unreal

assets = unreal.EditorAssetLibrary
animation = unreal.AnimationLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.AscendMeleeEditorLibrary
folder = '/Game/Combat/Ranged/Manny/BowCharge'
source = unreal.load_asset('/Game/Combat/Ranged/Manny/Manny_Archer_AS_Combo_Attack_05_04_Seq')
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
assert profile.ranged_light_stages[-1].montage.get_name() == 'AM_Manny_Archer_Combo_05_04'
assert abs(animation.get_time_at_frame(source,1) - 1/60) < .0001

# Source frame 44 has a planted crouch. The second shot snaps out at frame 62,
# immediately before the source lifts the legs. Copy only the upper-body recoil.
plant = 44
options = unreal.AnimPoseEvaluationOptions()
tracks = animation.get_animation_track_names(source)
poses = {f: unreal.AnimPoseExtensions.get_anim_pose_at_time(source,f/60,options) for f in range(13,85)}

def clip(name, frames):
    path = folder + '/AS_FinisherCharge_' + name
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    seq = assets.duplicate_asset(source.get_path_name(),path)
    assert seq
    controller = seq.controller
    controller.open_bracket('Sample light finisher with planted stance',False)
    try:
        controller.set_number_of_frames(unreal.FrameNumber(len(frames)-1),False)
        for bone in tracks:
            label = str(bone)
            fixed = label in ('root','pelvis','center_of_mass','interaction') or label.startswith(('thigh_','calf_','foot_','ball_','ik_foot_'))
            keys = [unreal.AnimPoseExtensions.get_bone_pose(poses[plant if fixed else f],bone,unreal.AnimPoseSpaces.LOCAL) for f in frames]
            assert controller.set_bone_track_keys(bone,[k.translation for k in keys],[k.rotation for k in keys],[k.scale3d for k in keys],False)
    finally:
        controller.close_bracket(False)
    animation.remove_all_animation_notify_tracks(seq)
    assert library.sync_foot_ik_tracks(seq)
    assert assets.save_loaded_asset(seq)
    return seq

def montage(name,seq,loop=None):
    path = folder+'/'+name
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation',seq)
    factory.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
    result = tools.create_asset(name,folder,unreal.AnimMontage,factory)
    assert library.set_montage_slot(result,'RangedSlot')
    if loop:
        assert library.configure_bow_draw_loop(result,loop)
    else:
        assert library.set_ranged_timing(result,(62-56)/60,.26,seq.get_play_length()-.04,.10)
    assert assets.save_loaded_asset(result)
    return result

start = clip('Draw',range(13,57))
# Mirror a short portion of the settled draw so a held button never jumps at the seam.
hold = clip('Hold',[56,57,58,59,60,59,58,57,56])
end = clip('Release',range(56,85))
draw = montage('AM_FinisherCharge_Draw',start,hold)
release = montage('AM_FinisherCharge_Release',end)

# Verify planted root, pelvis, both feet, IK orientation and continuous segment boundaries.
reference = {}
last_pose = None
for segment in (start,hold,end):
    for f in range(animation.get_num_frames(segment)+1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(segment,f/60,options)
        def bone(label):
            return unreal.AnimPoseExtensions.get_bone_pose(pose,label,unreal.AnimPoseSpaces.WORLD)
        for label in ('root','pelvis','foot_l','foot_r'):
            pos = bone(label).translation
            assert (reference.setdefault(label,pos)-pos).length()<.15,(segment,label,f)
        for side in ('l','r'):
            foot,ik=bone('foot_'+side),bone('ik_foot_'+side)
            dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
            assert (foot.translation-ik.translation).length()<1.1 and math.degrees(2*math.acos(min(1,dot)))<2
        hands=[bone(label).translation for label in ('hand_l','hand_r')]
        if f==0 and last_pose:
            assert max((a-b).length() for a,b in zip(hands,last_pose))<.5
        last_pose=hands
profile.set_editor_property('bow_draw_montage',draw)
profile.set_editor_property('bow_release_montage',release)
assert assets.save_loaded_asset(profile)
print('FINISHER_CHARGE_VERIFIED')

# Rebase the grounded draw and bind the full release/roll as the playable finisher.
import runpy
from pathlib import Path
runpy.run_path(str(Path(unreal.Paths.project_dir(),'Scripts/SetupArcherRollFinisher.py')))
