"""Measure the same window-speed metric on the shipped combo 01 to calibrate expectations."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Melee'
WINDOWS = [(.10, .27), (.13, .48), (.10, .22), (.17, .40)]

profile = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
TIP = unreal.Vector(0.0, attachment.get_editor_property('static_mesh').get_bounds().box_extent.y * 0.92, 0.0)


def window_metric(sequence, start, duration, samples=120):
    length = sequence.get_play_length()
    points = []
    for k in range(samples + 1):
        t = length * k / samples
        points.append((t, (unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'hand_r', t, False) * offset).transform_location(TIP)))
    speeds = [(points[k][0], (points[k][1] - points[k - 1][1]).length() / (points[k][0] - points[k - 1][0])) for k in range(1, len(points))]
    peak = max(s for _, s in speeds)
    inside = [s for t, s in speeds if start <= t <= start + duration]
    return {
        'length': round(length, 3),
        'peak_speed': round(peak, 1),
        'window_mean_over_peak': round(sum(inside) / len(inside) / peak, 3) if inside and peak else 0.0,
        'window_max_over_peak': round(max(inside) / peak, 3) if inside and peak else 0.0,
        'first_burst_start': round(next((t for t, s in speeds if s >= peak * .3), -1), 3),
    }


report = {'combo01_authored': {}, 'combo02_copied': {}}
for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_{str(i).zfill(2)}_Seq')
    start, duration = WINDOWS[i - 1]
    report['combo01_authored'][f'01_{i}'] = window_metric(seq, start, duration)
for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack02/Manny_Saber_Combo_Attack_02_{str(i).zfill(2)}_Seq')
    start, duration = WINDOWS[i - 1]
    report['combo02_copied'][f'02_{i}'] = window_metric(seq, start, duration)

Path(unreal.Paths.project_saved_dir(), 'ComboWindowMetric.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBO_WINDOW_METRIC_DONE')
