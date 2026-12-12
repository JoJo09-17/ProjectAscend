"""Verify saved branch references, damage windows, root tracks and sampled IK."""
import json
import math
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
rows = json.loads((saved/'SaberLightFourthHeavyPrepared.json').read_text(encoding='utf-8'))
report = []
for row in rows:
    profile = unreal.load_asset(row['profile'])
    stages = profile.light_fourth_heavy_follow_ups
    assert len(stages) == 4 and profile.allow_mixed_combos
    attack = stages[row['stage']-1]
    montage = attack.montage
    sequence = unreal.load_asset(row['sequence'])
    assert montage.get_path_name() == row['montage']
    assert montage.get_editor_property('skeleton') == profile.light_attacks[3].montage.get_editor_property('skeleton')
    assert unreal.AscendMeleeEditorLibrary.get_montage_slot(montage) == 'MeleeSlot'
    assert unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage) == 1
    assert unreal.AscendMeleeEditorLibrary.get_melee_blink_notify_count(montage) == 0
    assert not attack.blink_behind_locked_target
    assert attack.play_rate > 0
    flight=attack.get_editor_property('flying_blade')
    if row['stage']<4:
        assert flight and len(flight.grip_relative_samples)>100
        assert attack.combo_transition_time >= flight.catch_time
    else:
        assert not flight and attack.combo_transition_time == -1
    assert sequence.get_editor_property('enable_root_motion') and sequence.get_editor_property('force_root_lock')
    assert abs(sequence.get_play_length()-montage.get_play_length()) < .002
    events = [e for e in unreal.AnimationLibrary.get_animation_notify_events(montage)
              if isinstance(e.notify_state_class, unreal.AscendMeleeWindow)]
    start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(events[0])
    end = start + unreal.AnimationLibrary.get_anim_notify_event_duration(events[0])
    assert 0 < start < end < montage.get_play_length()-.18
    if flight:
        assert abs(start-flight.release_time)<.002 and abs(end-flight.catch_time)<.002
    samples = []
    for index in range(41):
        t = sequence.get_play_length()*index/40
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, t, unreal.AnimPoseEvaluationOptions())
        entry = {'time':t}
        for side in ('l', 'r'):
            foot = unreal.AnimPoseExtensions.get_bone_pose(pose, 'foot_'+side, unreal.AnimPoseSpaces.WORLD)
            ik = unreal.AnimPoseExtensions.get_bone_pose(pose, 'ik_foot_'+side, unreal.AnimPoseSpaces.WORLD)
            distance = (foot.translation-ik.translation).length()
            dot = abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
            angle = math.degrees(2*math.acos(min(1., dot)))
            assert distance < 1. and angle < 2., (row['sequence'],t,side,distance,angle)
            entry[side] = {'position_error_cm':distance,'rotation_error_deg':angle}
        samples.append(entry)
    root_start = unreal.AnimationLibrary.get_bone_pose_for_time(sequence,'root',0.,False).translation
    root_end = unreal.AnimationLibrary.get_bone_pose_for_time(sequence,'root',sequence.get_play_length(),False).translation
    report.append(dict(role=row['role'],stage=row['stage'],montage=row['montage'],
                       hit_start=start,hit_end=end,root_travel_cm=(root_end-root_start).length(),samples=samples))
(saved/'SaberLightFourthHeavyVerification.json').write_text(json.dumps({'status':'passed','stages':report},indent=2),encoding='utf-8')
print('SABER_LIGHT_FOURTH_HEAVY_VERIFIED', len(report))
