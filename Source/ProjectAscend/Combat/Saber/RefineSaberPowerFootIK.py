"""Refine only Power's rapid flips to 720 Hz, retaining its original IK hierarchy."""
import json
import math
from pathlib import Path
import unreal


def _error(a, b):
    dot = abs(sum(getattr(a.rotation, axis) * getattr(b.rotation, axis) for axis in ('x', 'y', 'z', 'w')))
    return (a.translation - b.translation).length(), math.degrees(2 * math.acos(min(1., dot)))


def _pose(sequence, time):
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
    options.set_editor_property('should_retarget', False)
    options.set_editor_property('incorporate_root_motion_into_pose', True)
    return unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, time, options)


def _bone(pose, name, local=False):
    return unreal.AnimPoseExtensions.get_bone_pose(pose, name,
        unreal.AnimPoseSpaces.LOCAL if local else unreal.AnimPoseSpaces.WORLD)


def _write(controller, name, keys):
    assert controller.set_bone_track_keys(name, [key.translation for key in keys],
        [key.rotation for key in keys], [key.scale3d for key in keys], False), str(name)


def refine_power_foot_ik(sequence, save=False):
    assert isinstance(sequence, unreal.AnimSequence)
    assert sequence.get_name() == 'SaberPower_AS_Power_Attack_Seq', 'Refinement is scoped to Saber Power'
    original = unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/17_Power_Attack/AS_Power_Attack_Seq')
    assert original
    controller = sequence.get_editor_property('controller')
    assert controller
    model = controller.get_model_interface()
    rate = model.get_frame_rate()
    old_frequency = rate.numerator / rate.denominator
    frequency = 720.
    assert old_frequency in (240., 720.), old_frequency
    names = model.get_bone_track_names()
    old_keys = {name: [] for name in names}
    new_keys = {name: [] for name in names}
    count = round(sequence.get_play_length() * frequency) + 1
    times = sorted({0., sequence.get_play_length()} | {index / frequency for index in range(count)}
                   | {(index + .5) / frequency for index in range(count - 1)}
                   | {min(sequence.get_play_length(), index / 61. + .0037)
                      for index in range(math.ceil(sequence.get_play_length() * 61))})
    visible_before = {}
    for time in times:
        pose = _pose(sequence, time)
        visible_before[time] = {name: _bone(pose, name) for name in ('root', 'pelvis', 'foot_l', 'foot_r')}
        if abs(time * frequency - round(time * frequency)) < .00001:
            for name in names:
                new_keys[name].append(_bone(pose, name, local=True))
        if abs(time * old_frequency - round(time * old_frequency)) < .00001:
            for name in names:
                old_keys[name].append(_bone(pose, name, local=True))
    assert all(len(keys) == count for keys in new_keys.values())
    assert all(len(keys) == model.get_number_of_keys() for keys in old_keys.values())
    report = {'sequence': sequence.get_path_name(), 'old_rate': old_frequency, 'rate': frequency, 'samples': len(times)}
    try:
        if old_frequency != frequency:
            controller.open_bracket('Refine Saber Power rapid flips for stable foot IK', False)
            try:
                controller.set_frame_rate(unreal.FrameRate(numerator=720, denominator=1), False)
                for name, keys in new_keys.items():
                    _write(controller, name, keys)
            finally:
                controller.close_bracket(False)
        # This existing editor helper calls NotifyPopulated (not Python exposed),
        # synchronizing the runtime sampling rate and restoring the authored root.
        assert unreal.AscendMeleeEditorLibrary.restore_authored_root_motion(sequence, original)
        assert sequence.get_editor_property('number_of_sampled_keys') == count
        assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
        worst_distance = worst_angle = visible_distance = visible_angle = original_key_error = 0.
        for time in times:
            pose = _pose(sequence, time)
            for name, previous in visible_before[time].items():
                distance, angle = _error(previous, _bone(pose, name))
                visible_distance, visible_angle = max(visible_distance, distance), max(visible_angle, angle)
                if abs(time * old_frequency - round(time * old_frequency)) < .00001:
                    original_key_error = max(original_key_error, distance)
            for side in ('l', 'r'):
                distance, angle = _error(_bone(pose, 'foot_' + side), _bone(pose, 'ik_foot_' + side))
                if distance > worst_distance:
                    report['peak_time'], report['peak_side'] = time, side
                worst_distance, worst_angle = max(worst_distance, distance), max(worst_angle, angle)
        report.update(max_ik_error_cm=worst_distance, max_ik_angle_degrees=worst_angle,
                      max_visible_pose_change_cm=visible_distance, max_visible_pose_change_degrees=visible_angle,
                      original_key_pose_change_cm=original_key_error)
        assert original_key_error < .001, report
        assert visible_distance < 1. and visible_angle < 2., 'Refinement changed the authored visible pose beyond tolerance'
        assert worst_distance < 1. and worst_angle < 2., report
        if save:
            assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
        report['status'] = 'passed'
    except Exception:
        controller.open_bracket('Restore Saber Power tracks after failed refinement', False)
        try:
            controller.set_frame_rate(rate, False)
            for name, keys in old_keys.items():
                _write(controller, name, keys)
        finally:
            controller.close_bracket(False)
        if old_frequency == 240.:
            assert unreal.AscendMeleeEditorLibrary.refine_fighter_skill_foot_ik(sequence, 240)
        else:
            assert unreal.AscendMeleeEditorLibrary.restore_authored_root_motion(sequence, original)
        report['status'] = 'failed_and_restored'
        Path(unreal.Paths.project_saved_dir(), 'SaberPowerFootIKRepair.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        raise
    Path(unreal.Paths.project_saved_dir(), 'SaberPowerFootIKRepair.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('SABER_POWER_FOOT_IK_REPAIRED', report)
    return report


if __name__ == '__main__':
    asset = unreal.load_asset('/Game/Combat/Saber/Skills/Power/Manny/SaberPower_AS_Power_Attack_Seq')
    refine_power_foot_ik(asset, save=True)
