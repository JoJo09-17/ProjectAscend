"""Anchor the heavy combo windows on each stage's blade speed peak, calibrated by combo 01."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Melee'
WINDOWS = [(.10, .27), (.13, .48), (.10, .22), (.17, .40)]
SAMPLES = 200
MIN_START = 0.06
MIN_DURATION = 0.18

profile = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
TIP = unreal.Vector(0.0, attachment.get_editor_property('static_mesh').get_bounds().box_extent.y * 0.92, 0.0)


def curve(sequence):
    length = sequence.get_play_length()
    points = []
    for k in range(SAMPLES + 1):
        t = length * k / SAMPLES
        points.append((t, (unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'hand_r', t, False) * offset).transform_location(TIP)))
    return length, [(points[k][0], (points[k][1] - points[k - 1][1]).length() / (points[k][0] - points[k - 1][0]))
                    for k in range(1, len(points))]


def contains_peak(sequence, start, duration):
    _, speeds = curve(sequence)
    peak = max(s for _, s in speeds)
    inside = [s for t, s in speeds if start <= t <= start + duration]
    return round(max(inside) / peak, 3) if inside and peak else 0.0


report = {'calibration': {}, 'proposal': {}}
leads_in, leads_out = [], []
for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_{str(i).zfill(2)}_Seq')
    _, speeds = curve(seq)
    peak_time = max(speeds, key=lambda p: p[1])[0]
    start, duration = WINDOWS[i - 1]
    lead_in = round(peak_time - start, 3)
    lead_out = round(start + duration - peak_time, 3)
    leads_in.append(lead_in)
    leads_out.append(lead_out)
    report['calibration'][f'01_{i}'] = {'peak_time': round(peak_time, 3), 'window': [start, round(start + duration, 3)],
                                        'lead_in': lead_in, 'lead_out': lead_out,
                                        'contains_peak': contains_peak(seq, start, duration)}
leads_in.sort()
leads_out.sort()
median_in = leads_in[len(leads_in) // 2]
median_out = leads_out[len(leads_out) // 2]
report['median_lead_in'] = median_in
report['median_lead_out'] = median_out

for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack02/Manny_Saber_Combo_Attack_02_{str(i).zfill(2)}_Seq')
    length, speeds = curve(seq)
    peak_time = max(speeds, key=lambda p: p[1])[0]
    start = max(MIN_START, round(peak_time - median_in, 3))
    duration = round(max(MIN_DURATION, median_in + median_out), 3)
    duration = round(min(duration, length - start - 0.02), 3)
    report['proposal'][f'02_{i}'] = {
        'length': round(length, 3),
        'peak_time': round(peak_time, 3),
        'proposed_start': start,
        'proposed_duration': duration,
        'proposed_end': round(start + duration, 3),
        'contains_peak': contains_peak(seq, start, duration),
    }

Path(unreal.Paths.project_saved_dir(), 'ComboWindowAnchor.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBO_WINDOW_ANCHOR_DONE')
