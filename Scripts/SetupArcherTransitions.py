"""Tune the Azure Archer's authored transitions without changing notify times or dash distance."""
from pathlib import Path
import runpy,unreal

root=Path(unreal.Paths.project_dir())
runpy.run_path(str(root/'Scripts/SetupArcherRollFinisher.py'))
p=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Archer').combat_profile
def blend(montage, key, duration):
    setting=montage.get_editor_property(key)
    setting.set_editor_property('blend_time',duration)
    montage.set_editor_property(key,setting)

for m,entry,exit_time in [(p.get_editor_property('bow_draw_montage'),.14,.12),(p.get_editor_property('bow_release_montage'),.115,.16)]:
    blend(m,'blend_in',entry)
    blend(m,'blend_out',exit_time)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
p.set_editor_property('locomotion_transition_blend_time',.16)
p.set_editor_property('locomotion_transition_play_rate',1.25)
d=p.dodge
d.blend_in_time=.095
p.set_editor_property('dodge',d)
assert unreal.EditorAssetLibrary.save_loaded_asset(p,False)
# IK retargeting scaled the animated pelvis travel, while the gameplay rig
# kept Manny's original root track. Restore the planted pelvis reference in
# the three playable light shots; preserve their authored root motion and lean.
al=unreal.AnimationLibrary
lib=unreal.AscendMeleeEditorLibrary
folder='/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Animations/'
for ending in ('01','02','03_Backward'):
    clip=unreal.load_asset(folder+'AzureDemonGirl_Manny_Archer_AS_Combo_Attack_05_'+ending+'_Seq')
    opts=unreal.AnimPoseEvaluationOptions()
    opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.RAW)
    keys=[]
    for f in range(al.get_num_frames(clip)+1):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,al.get_time_at_frame(clip,f),opts)
        keys.append(unreal.AnimPoseExtensions.get_bone_pose(pose,'pelvis',unreal.AnimPoseSpaces.LOCAL))
    origin=keys[0].translation
    if max((k.translation.x-origin.x)**2+(k.translation.y-origin.y)**2 for k in keys)<.01:continue
    corrected=[unreal.Vector(origin.x,origin.y,k.translation.z) for k in keys]
    assert clip.controller.set_bone_track_keys('pelvis',corrected,[k.rotation for k in keys],[k.scale3d for k in keys],False)
    assert lib.sync_foot_ik_tracks(clip)
    assert unreal.EditorAssetLibrary.save_loaded_asset(clip,False)
print('ARCHER_TRANSITION_ASSETS_READY')
