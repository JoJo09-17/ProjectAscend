"""Read persisted Saber single-attack assets, timing, IK, root travel and LB input."""
import json
import math
from pathlib import Path
import unreal

SAVED = Path(unreal.Paths.project_saved_dir())
setup = json.loads((SAVED / 'SaberIaidoPowerSetup.json').read_text(encoding='utf-8'))
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
target = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
LIB = unreal.AscendMeleeEditorLibrary
opts = unreal.AnimPoseEvaluationOptions()


def ordinary_signature():
    return {
        'light': [s.export_text() for s in profile.light_attacks],
        'heavy': [s.export_text() for s in profile.heavy_attacks],
        'attachments': [a.export_text() for a in profile.weapon_attachments],
        'blade_base_offset': profile.blade_base_offset.export_text(),
        'blade_rotation': profile.blade_rotation.export_text(),
        'blade_length': profile.blade_length,
    }


def pose_at(sequence, time):
    return unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, time, opts)


def bone(pose, name):
    return unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD)


def errors(a, b):
    distance = (a.translation - b.translation).length()
    dot = abs(sum(getattr(a.rotation, key) * getattr(b.rotation, key) for key in ('x', 'y', 'z', 'w')))
    return distance, math.degrees(2 * math.acos(min(1., dot)))


assert ordinary_signature() == setup['ordinary_before'], 'Ordinary attacks or weapon changed'
assert abs(profile.saber_skill1.cooldown_seconds - 5.) < .0001
assert len(profile.saber_skill1.stages) == 4
results = []
for row in setup['skills']:
    skill = profile.get_editor_property(row['property'])
    assert skill.get_path_name() == row['skill']
    assert skill.execution == unreal.AscendMeleeSkillExecution.SINGLE_ATTACK
    assert len(skill.stages) == 1
    assert str(skill.input_tag.get_editor_property('tag_name')) == row['tag']
    assert abs(skill.activation_energy_cost - row['cost']) < .0001
    assert abs(skill.cooldown_seconds - row['cooldown']) < .0001
    assert skill.require_target == (row['blink'] is not None)
    assert skill.use_airborne_root_motion == row['airborne']
    assert skill.enable_area_hitboxes and not skill.enable_rush_tracking
    assert skill.rush_energy_cost_per_punch == 0
    assert skill.allow_dodge_cancel and skill.can_interrupt_light_attack
    assert (skill.single_hitbox_half_extent - unreal.Vector(*row['extent'])).length() < .01
    assert (skill.single_hitbox_offset - unreal.Vector(*row['offset'])).length() < .01
    stage = skill.stages[0]
    assert abs(stage.damage - row['damage']) < .0001 and stage.play_rate == 1
    assert stage.blink_behind_locked_target == (row['blink'] is not None)
    assert abs(stage.blink_behind_distance - 130.) < .001 and abs(stage.blink_max_target_range - 1200.) < .001
    sequence = unreal.load_asset(row['sequence'])
    source = unreal.load_asset(row['source'])
    montage = stage.montage
    assert montage.get_path_name() == row['montage']
    assert sequence.get_editor_property('skeleton') == target.get_editor_property('skeleton')
    assert abs(sequence.get_play_length() - source.get_play_length()) < .001
    assert abs(montage.get_play_length() - source.get_play_length()) < .001
    assert sequence.get_editor_property('enable_root_motion') and sequence.get_editor_property('force_root_lock')
    sample_rate = 720 if row['name'] == 'Power' else 240
    source_rate = sequence.get_editor_property('data_model_interface').get_frame_rate()
    target_rate = sequence.get_editor_property('platform_target_frame_rate').get_editor_property('default')
    assert source_rate.numerator / source_rate.denominator == sample_rate
    assert target_rate.numerator / target_rate.denominator == sample_rate
    assert sequence.get_editor_property('number_of_sampled_keys') == round(sequence.get_play_length() * sample_rate) + 1
    assert str(LIB.get_montage_slot(montage)) == 'MeleeSlot'
    assert LIB.get_melee_window_count(montage) == 1
    assert LIB.get_melee_blink_notify_count(montage) == int(row['blink'] is not None)
    events = unreal.AnimationLibrary.get_animation_notify_events(montage)
    windows = [event for event in events if isinstance(event.get_editor_property('notify_state_class'), unreal.AscendFighterSkillWindow)]
    assert len(windows) == 1, 'Damage must use the native branching skill window'
    start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(windows[0])
    duration = unreal.AnimationLibrary.get_anim_notify_event_duration(windows[0])
    assert abs(start - row['hit_start']) < .001 and abs(duration - row['hit_duration']) < .001
    if row['blink'] is not None:
        blinks = [event for event in events if isinstance(event.get_editor_property('notify'), unreal.AscendBlinkBehindTargetNotify)]
        assert len(blinks) == 1
        blink_time = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(blinks[0])
        assert abs(blink_time - row['blink']) < .001 and blink_time < start

    length = sequence.get_play_length()
    # Include every resampled key and midpoint as well as unrelated 61 Hz times.
    # Sparse 30 Hz samples miss both sharp source peaks and nonlinear IK errors.
    times = ({0., length} | {min(length, k / sample_rate) for k in range(round(length * sample_rate) + 1)}
             | {(k + .5) / sample_rate for k in range(round(length * sample_rate))}
             | {min(length, k / 61. + .0037) for k in range(math.ceil(length * 61))})
    ik_distance = ik_angle = root_error = root_angle = max_root_planar = max_root_z = max_pelvis_planar = 0.
    max_source_root_planar = max_source_root_z = 0.
    first = pose_at(sequence, 0.)
    first_root, first_pelvis = bone(first, 'root'), bone(first, 'pelvis')
    first_relative = unreal.MathLibrary.make_relative_transform(first_pelvis, first_root)
    first_source_root = bone(pose_at(source, 0.), 'root')
    for time in sorted(times):
        pose = pose_at(sequence, time)
        root, pelvis = bone(pose, 'root'), bone(pose, 'pelvis')
        for side in ('l', 'r'):
            distance, angle = errors(bone(pose, 'foot_' + side), bone(pose, 'ik_foot_' + side))
            ik_distance, ik_angle = max(ik_distance, distance), max(ik_angle, angle)
        delta = root.translation - first_root.translation
        max_root_planar = max(max_root_planar, math.hypot(delta.x, delta.y))
        max_root_z = max(max_root_z, abs(delta.z))
        if row['blink'] is not None:
            pelvis_delta = pelvis.translation - first_pelvis.translation
        else:
            relative = unreal.MathLibrary.make_relative_transform(pelvis, root)
            pelvis_delta = relative.translation - first_relative.translation
            source_root = bone(pose_at(source, time), 'root')
            source_delta = source_root.translation - first_source_root.translation
            max_source_root_planar = max(max_source_root_planar, math.hypot(source_delta.x, source_delta.y))
            max_source_root_z = max(max_source_root_z, abs(source_delta.z))
            distance, angle = errors(root, source_root)
            root_error, root_angle = max(root_error, distance), max(root_angle, angle)
        max_pelvis_planar = max(max_pelvis_planar, math.hypot(pelvis_delta.x, pelvis_delta.y))
    assert ik_distance < 1. and ik_angle < 2., (row['name'], ik_distance, ik_angle)
    last = pose_at(sequence, length)
    last_root, last_pelvis = bone(last, 'root'), bone(last, 'pelvis')
    if row['blink'] is not None:
        assert max_root_planar < .5 and max_pelvis_planar < 1., (max_root_planar, max_pelvis_planar)
    else:
        assert root_error < 1. and root_angle < 2., (root_error, root_angle)
        assert abs(max_root_planar - max_source_root_planar) < 1., (max_root_planar, max_source_root_planar)
        assert abs(max_root_z - max_source_root_z) < 1., (max_root_z, max_source_root_z)
        assert (last_root.translation - first_root.translation).length() < 1.
        last_relative = unreal.MathLibrary.make_relative_transform(last_pelvis, last_root)
        assert (last_relative.translation - first_relative.translation).length() < 2., 'Pelvis accumulated travel'
        assert max_pelvis_planar < 65., max_pelvis_planar
    results.append({'name': row['name'], 'length': length, 'sample_rate': sample_rate,
                    'hit_start': start, 'hit_end': start + duration,
                    'max_ik_error_cm': ik_distance, 'max_ik_angle_degrees': ik_angle,
                    'max_root_planar_cm': max_root_planar, 'max_root_height_cm': max_root_z,
                    'max_source_root_planar_cm': max_source_root_planar, 'max_source_root_height_cm': max_source_root_z,
                    'max_pelvis_planar_cm': max_pelvis_planar,
                    'max_source_root_error_cm': root_error, 'max_source_root_angle_degrees': root_angle})

context = unreal.load_asset('/Game/Input/IMC_Default')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
for key, action in [('Gamepad_LeftShoulder', 'IA_GamepadSkill2'), ('Gamepad_RightShoulder', 'IA_GamepadSkill1'),
                    ('Gamepad_RightTriggerAxis', 'IA_GamepadSkill3'), ('Gamepad_FaceButton_Left', 'IA_GamepadLightAttack')]:
    owners = [mapping.action.get_name() for mapping in mappings if str(mapping.key.get_editor_property('key_name')) == key]
    assert owners == [action], (key, owners)
assert ordinary_signature() == setup['ordinary_before']
(SAVED / 'SaberIaidoPowerAssetsVerification.json').write_text(json.dumps({'status': 'passed', 'skills': results,
    'ordinary_combos_and_weapon_preserved': True, 'spin_cooldown': 5., 'input_verified': True}, indent=2), encoding='utf-8')
print('SABER_IAIDO_POWER_ASSETS_VERIFIED', results)
