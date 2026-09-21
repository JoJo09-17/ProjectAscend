import unreal, json, math
from pathlib import Path

saved = Path(unreal.Paths.project_saved_dir())
setup = json.loads((saved/'SaberStatesSetup.json').read_text())
target = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
max_position_error = 0.0
max_rotation_error = 0.0
for row in setup['sequences']:
    seq = unreal.load_asset(row['target'])
    assert seq.get_editor_property('skeleton') == target.get_editor_property('skeleton')
    assert not seq.get_editor_property('enable_root_motion') and seq.get_editor_property('force_root_lock')
    for fraction in [0,.125,.25,.375,.5,.625,.75,.875,1]:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,seq.get_play_length()*fraction,unreal.AnimPoseEvaluationOptions())
        for side in ['l','r']:
            foot = unreal.AnimPoseExtensions.get_bone_pose(pose,'foot_'+side,unreal.AnimPoseSpaces.WORLD)
            ik = unreal.AnimPoseExtensions.get_bone_pose(pose,'ik_foot_'+side,unreal.AnimPoseSpaces.WORLD)
            distance = (foot.translation-ik.translation).length()
            # Angular distance is stable even when Euler angles cross a singularity.
            dot = abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in ['x','y','z','w']))
            angle = math.degrees(2*math.acos(min(1.0,dot)))
            assert math.isfinite(distance) and distance<1.0, f'{seq.get_name()} phase={fraction} foot={side} position={distance}'
            assert math.isfinite(angle) and angle<2.0, f'{seq.get_name()} phase={fraction} foot={side} rotation={angle}'
            max_position_error=max(max_position_error,distance)
            max_rotation_error=max(max_rotation_error,angle)
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
for name in ['relaxed_movement','combat_movement']:
    clips = profile.get_editor_property(name)
    for field in ['walk_start','walk_stop','run_start','run_stop']:
        array = clips.get_editor_property(field)
        assert len(array)==9 and all(array), name+'/'+field
    assert all(clips.get_editor_property('jump_'+phase) for phase in ['start','loop','end'])
for field in ['idle_to_combat','combat_to_idle','walk_to_combat','combat_to_walk','run_to_combat','combat_to_run']:
    assert profile.get_editor_property(field),field
blend = unreal.load_asset(setup['relaxed_blendspace'])
assert len(blend.get_editor_property('sample_data'))==27
(saved/'SaberStatesVerification.json').write_text(json.dumps({
    'status':'complete','sequences':len(setup['sequences']),
    'max_foot_ik_position_error_cm':max_position_error,'max_foot_ik_rotation_error_degrees':max_rotation_error,
},indent=2))
unreal.log('SABER_STATES_VERIFIED')
