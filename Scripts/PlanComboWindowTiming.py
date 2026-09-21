"""Place hit windows on the first strike burst, calibrated by the authored combo 01 windows."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Melee'
SRC = '/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack'
# Windows authored on the shipped first combo: the calibration reference.
AUTHORED = {'1': (0.10, 0.27), '2': (0.13, 0.48), '3': (0.10, 0.22), '4': (0.17, 0.40)}
SAMPLES = 200
BURST_THRESHOLD = 0.30   # of the stage's own peak tip speed
HOLD_THRESHOLD = 0.35    # of the burst peak: below this the strike is considered over

profile = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
mesh = attachment.get_editor_property('static_mesh')
TIP = unreal.Vector(0.0, mesh.get_bounds().box_extent.y * 0.92, 0.0)


def speed_curve(sequence):
    length = sequence.get_play_length()
    points = []
    for k in range(SAMPLES + 1):
        t = length * k / SAMPLES
        points.append((t, (unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'hand_r', t, False) * offset).transform_location(TIP)))
    return length, [(points[k][0], (points[k][1] - points[k - 1][1]).length() / (points[k][0] - points[k - 1][0]))
                    for k in range(1, len(points))]


def first_burst(curve):
    """First contiguous fast region: the damaging strike, not a later flourish."""
    peak = max(s for _, s in curve)
    armed = False
    for t, s in curve:
        if not armed and s >= peak * BURST_THRESHOLD:
            armed = True
            start = t
            burst_peak = s
        elif armed:
            burst_peak = max(burst_peak, s)
    if not armed:
        return None
    start, burst_peak = None, 0.0
    for t, s in curve:
        if start is None:
            if s >= peak * BURST_THRESHOLD:
                start, burst_peak = t, s
            continue
        burst_peak = max(burst_peak, s)
        if s < burst_peak * HOLD_THRESHOLD:
            return start, t, peak, burst_peak
    return start, curve[-1][0], peak, burst_peak


report = {'calibration': {}, 'combo02': {}}
leads_in, leads_out = [], []
for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_{str(i).zfill(2)}_Seq')
    length, curve = speed_curve(seq)
    burst = first_burst(curve)
    authored_start, authored_duration = AUTHORED[str(i)]
    authored_end = authored_start + authored_duration
    if burst:
        start, end, peak, burst_peak = burst
        lead_in, lead_out = round(authored_start - start, 3), round(authored_end - end, 3)
        leads_in.append(lead_in)
        leads_out.append(lead_out)
        report['calibration'][f'01_{i}'] = {
            'length': round(length, 3), 'burst': [round(start, 3), round(end, 3)],
            'authored': [authored_start, round(authored_end, 3)],
            'lead_in': lead_in, 'lead_out': lead_out,
            'peak_speed': round(peak, 1), 'burst_peak': round(burst_peak, 1),
        }
report['lead_in_median'] = round(sorted(leads_in)[len(leads_in) // 2], 3)
report['lead_out_median'] = round(sorted(leads_out)[len(leads_out) // 2], 3)

for i in range(1, 5):
    seq = unreal.load_asset(f'{SRC}/02_Combo_Attack_02/Combo_Attack_02_{str(i).zfill(2)}_Seq')
    length, curve = speed_curve(seq)
    burst = first_burst(curve)
    if not burst:
        report['combo02'][f'02_{i}'] = {'length': round(length, 3), 'burst': None}
        continue
    start, end, peak, burst_peak = burst
    proposed_start = max(0.02, round(start + report['lead_in_median'], 3))
    proposed_end = min(length - 0.02, round(end + report['lead_out_median'], 3))
    report['combo02'][f'02_{i}'] = {
        'length': round(length, 3),
        'burst': [round(start, 3), round(end, 3)],
        'peak_speed': round(peak, 1), 'burst_peak': round(burst_peak, 1),
        'proposed_start': proposed_start,
        'proposed_duration': round(proposed_end - proposed_start, 3),
        'proposed_end': proposed_end,
        'speed_curve': [[round(t, 3), round(s, 1)] for t, s in curve[::5]],
    }

Path(unreal.Paths.project_saved_dir(), 'ComboWindowPlan.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBO_WINDOW_PLAN_DONE')
