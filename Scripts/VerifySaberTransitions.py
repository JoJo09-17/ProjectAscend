"""Verify saved timing and sample retargeted attack poses at subframe times."""
import json, math
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
report = json.loads((saved / 'SaberTransitionTuning.json').read_text())
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert abs(profile.get_editor_property('combat_pose_blend_time') - .24) < 1e-5
assert abs(profile.get_editor_property('locomotion_transition_play_rate') - .9) < 1e-5
poses_report = []
for row in report['attacks']:
    montage = unreal.load_asset(row['montage'])
    stage = profile.get_editor_property(row['kind'])[row['stage'] - 1]
    assert stage.get_editor_property('montage') == montage
    assert abs(stage.get_editor_property('play_rate') - row['rate_after']) < 1e-5
    events = [(str(e.get_editor_property('notify_name')),
               unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),
               unreal.AnimationLibrary.get_anim_notify_event_duration(e))
              for e in unreal.AnimationLibrary.get_animation_notify_events(montage)]
    assert [list(e) for e in events] == row['notifies']
    # Montage.GetAnimationPose is intentionally unsupported by UE; inspect its assigned sequence.
    dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        montage.get_path_name().split('.')[0], unreal.AssetRegistryDependencyOptions())
    sequences = []
    for dependency in dependencies:
        if str(dependency).startswith('/Game/'):
            asset = unreal.load_asset(str(dependency))
            if isinstance(asset, unreal.AnimSequence):
                sequences.append(asset)
    assert len(sequences) == 1, (montage.get_name(), sequences)
    sequence = sequences[0]
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.COMPRESSED)
    options.set_editor_property('incorporate_root_motion_into_pose', False)
    max_ik_distance = max_ik_angle = 0.
    times = [min(sequence.get_play_length(), i/61. + .0037)
             for i in range(math.ceil(sequence.get_play_length()*61))]
    for time in times:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, time, options)
        for side in ('l', 'r'):
            foot = unreal.AnimPoseExtensions.get_bone_pose(pose, 'foot_' + side, unreal.AnimPoseSpaces.WORLD)
            ik = unreal.AnimPoseExtensions.get_bone_pose(pose, 'ik_foot_' + side, unreal.AnimPoseSpaces.WORLD)
            distance = (foot.translation - ik.translation).length()
            assert math.isfinite(distance)
            max_ik_distance = max(max_ik_distance, distance)
            dot = abs(sum(getattr(foot.rotation, k)*getattr(ik.rotation, k) for k in 'xyzw'))
            max_ik_angle = max(max_ik_angle, math.degrees(2*math.acos(min(1., dot))))
    assert max_ik_distance < 1. and max_ik_angle < 2., (montage.get_name(), max_ik_distance, max_ik_angle)
    poses_report.append(dict(montage=montage.get_name(), samples=len(times),
                             max_ik_distance_cm=max_ik_distance, max_ik_angle_deg=max_ik_angle))
(saved / 'SaberTransitionVerification.json').write_text(json.dumps(poses_report, indent=2))
print('SABER_TRANSITIONS_VERIFIED', poses_report)
