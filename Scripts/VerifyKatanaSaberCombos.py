"""Verify Saber DA references, montage windows, root motion and sampled foot IK."""
import json
import math
from pathlib import Path
import unreal

root = '/Game/Combat/Melee'
profile = unreal.load_asset(root + '/Profiles/DA_Saber_Manny')
assert profile and profile.get_editor_property('allow_mixed_combos')
target = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
assert target
skeleton = target.get_editor_property('skeleton')
lib = unreal.AscendMeleeEditorLibrary
report = {'profile': profile.get_path_name(), 'stages': []}
for chain, prefix in [('light_attacks', 'AM_Manny_Saber_KatanaV02_Light01'),
                      ('heavy_attacks', 'AM_Manny_Saber_KatanaV02_Heavy')]:
    attacks = profile.get_editor_property(chain)
    assert len(attacks) == 4
    for index, attack in enumerate(attacks, 1):
        montage = attack.get_editor_property('montage')
        assert montage and montage.get_name() == f'{prefix}_{index:02d}'
        assert montage.get_editor_property('skeleton') == skeleton
        assert lib.get_montage_slot(montage) == 'MeleeSlot'
        assert lib.get_melee_window_count(montage) == 1
        assert lib.get_melee_blink_notify_count(montage) == (1 if chain == 'heavy_attacks' and index == 4 else 0)
        hit = [event for event in unreal.AnimationLibrary.get_animation_notify_events(montage)
               if str(event.get_editor_property('notify_name')) == 'AscendMeleeWindow']
        assert len(hit) == 1
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(hit[0])
        duration = unreal.AnimationLibrary.get_anim_notify_event_duration(hit[0])
        assert .05 <= start < start + duration < montage.get_play_length() - .05
        sequence_name = ('AS_Combo_Attack_01' if chain == 'light_attacks' else 'AS_Combo_Attack_05')
        sequence = unreal.load_asset(f'{root}/Manny/KatanaV02/Manny_Saber_{sequence_name}_{index:02d}_V02_Seq')
        assert sequence and sequence.get_editor_property('skeleton') == skeleton
        assert sequence.get_editor_property('enable_root_motion')
        assert sequence.get_editor_property('force_root_lock')
        assert abs(sequence.get_play_length() - montage.get_play_length()) < .02
        root_start = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'root', 0, False).translation
        root_end = unreal.AnimationLibrary.get_bone_pose_for_time(
            sequence, 'root', sequence.get_play_length() * .99, False).translation
        root_travel = (root_end - root_start).length()
        assert math.isfinite(root_travel)
        samples = []
        for fraction in (0, .25, .5, .75, .99):
            t = sequence.get_play_length() * fraction
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, t, unreal.AnimPoseEvaluationOptions())
            row = {'time': round(t, 3)}
            for side in ('l', 'r'):
                foot = unreal.AnimPoseExtensions.get_bone_pose(pose, 'foot_' + side, unreal.AnimPoseSpaces.WORLD)
                ik = unreal.AnimPoseExtensions.get_bone_pose(pose, 'ik_foot_' + side, unreal.AnimPoseSpaces.WORLD)
                distance = (foot.translation - ik.translation).length()
                dot = abs(sum(getattr(foot.rotation, axis) * getattr(ik.rotation, axis)
                              for axis in ('x', 'y', 'z', 'w')))
                angle = math.degrees(2 * math.acos(min(1.0, dot)))
                assert distance < 1.0 and angle < 2.0, (sequence.get_name(), side, t, distance, angle)
                row[side + '_ik_error_cm'] = round(distance, 3)
                row[side + '_ik_error_deg'] = round(angle, 3)
            samples.append(row)
        report['stages'].append({'chain': chain, 'stage': index, 'montage': montage.get_path_name(),
                                 'length': round(montage.get_play_length(), 3),
                                 'hit_start': round(start, 3), 'hit_end': round(start + duration, 3),
                                 'root_travel_cm': round(root_travel, 2),
                                 'damage': attack.get_editor_property('damage'),
                                 'play_rate': attack.get_editor_property('play_rate'),
                                 'ik_samples': samples})
report['status'] = 'passed'
Path(unreal.Paths.project_saved_dir(), 'KatanaSaberComboVerification.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_SABER_COMBOS_VERIFIED')
