import unreal,json,math
from pathlib import Path
setup=json.loads(Path(unreal.Paths.project_saved_dir(),'SaberLocomotionSetup.json').read_text())
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert profile.get_editor_property('locomotion_anim_class')==unreal.EditorAssetLibrary.load_blueprint_class(setup['blueprint'])
archer=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
assert archer.get_editor_property('locomotion_anim_class')==unreal.EditorAssetLibrary.load_blueprint_class('/Game/Combat/Ranged/Locomotion/ABP_Archer_Manny'), 'Archer must retain its own locomotion class'
report=[]
for row in setup['sequences']:
    sequence=unreal.load_asset(row['target'])
    assert sequence.get_editor_property('skeleton')==target.get_editor_property('skeleton')
    assert not sequence.get_editor_property('enable_root_motion')
    assert sequence.get_editor_property('force_root_lock')
    for time in [0,sequence.get_play_length()*.25,sequence.get_play_length()*.5,sequence.get_play_length()*.75]:
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence,time,unreal.AnimPoseEvaluationOptions())
        bones={name:unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD).translation for name in ['root','pelvis','head','hand_l','hand_r','foot_l','foot_r']}
        assert all(math.isfinite(v) for p in bones.values() for v in [p.x,p.y,p.z])
        assert (bones['head']-bones['pelvis']).length()>30
        assert (bones['hand_r']-bones['pelvis']).length()>15
        for side in ['l','r']:
            foot=unreal.AnimPoseExtensions.get_bone_pose(pose,'foot_'+side,unreal.AnimPoseSpaces.WORLD)
            target_ik=unreal.AnimPoseExtensions.get_bone_pose(pose,'ik_foot_'+side,unreal.AnimPoseSpaces.WORLD)
            assert (foot.translation-target_ik.translation).length()<1.0, f'{sequence.get_name()} foot IK target mismatch'
            delta=unreal.MathLibrary.normalized_delta_rotator(foot.rotation.rotator(),target_ik.rotation.rotator())
            assert max(abs(delta.pitch),abs(delta.yaw),abs(delta.roll))<2.0, f'{sequence.get_name()} foot IK rotation mismatch'
    report.append(row['target'])
Path(unreal.Paths.project_saved_dir(),'SaberLocomotionVerification.json').write_text(json.dumps({'status':'complete','sequences':report},indent=2))
unreal.log('SABER_LOCOMOTION_VERIFIED')
