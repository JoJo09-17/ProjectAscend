"""Densify combo interpolation before rebaking foot IK; retain the authored motion."""
import json, math
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
rows = json.loads((saved/'SaberTransitionTuning.json').read_text())['attacks']
report = []
options = unreal.AnimPoseEvaluationOptions()
options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
options.set_editor_property('should_retarget', False)
options.set_editor_property('incorporate_root_motion_into_pose', True)

def sample(seq, t):
    pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq, t, options)
    return {bone: unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
            for bone in ['root', 'pelvis', 'foot_l', 'foot_r', 'hand_r']}

for row in rows:
    dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        row['montage'].split('.')[0], unreal.AssetRegistryDependencyOptions())
    sequences = [unreal.load_asset(str(d)) for d in dependencies if str(d).startswith('/Game/')]
    sequences = [s for s in sequences if isinstance(s, unreal.AnimSequence)]
    assert len(sequences) == 1
    sequence = sequences[0]
    rate = sequence.get_editor_property('controller').get_model_interface().get_frame_rate()
    hz = rate.numerator / rate.denominator
    length = sequence.get_play_length()
    times = [min(length, i/hz) for i in range(round(length*hz)+1)]
    before = [sample(sequence, t) for t in times]
    assert unreal.AscendMeleeEditorLibrary.refine_fighter_skill_foot_ik(sequence, 240)
    max_distance = max_angle = 0.
    for t, old in zip(times, before):
        new = sample(sequence, t)
        for bone in old:
            max_distance = max(max_distance, (old[bone].translation-new[bone].translation).length())
            dot = abs(sum(getattr(old[bone].rotation, k)*getattr(new[bone].rotation, k) for k in 'xyzw'))
            max_angle = max(max_angle, math.degrees(2*math.acos(min(1., dot))))
    assert abs(sequence.get_play_length()-length) < 1e-5
    assert max_distance < .01 and max_angle < .1, (sequence.get_name(), max_distance, max_angle)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
    report.append(dict(sequence=sequence.get_path_name(), original_hz=hz, new_hz=240,
                       original_key_position_error_cm=max_distance, original_key_rotation_error_deg=max_angle))
(saved/'SaberComboIKRefinement.json').write_text(json.dumps(report, indent=2))
print('SABER_COMBO_IK_REFINED')
