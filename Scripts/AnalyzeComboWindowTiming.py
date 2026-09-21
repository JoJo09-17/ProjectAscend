"""Derive melee hit windows from blade-tip speed and validate against the authored combo 01."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Melee'
SRC = '/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack'
# Authored windows on the shipped first combo, used to check the derivation.
AUTHORED = {'01_1': (0.10, 0.27), '01_2': (0.13, 0.48), '01_3': (0.10, 0.22), '01_4': (0.17, 0.40)}

profile = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
mesh = attachment.get_editor_property('static_mesh')
extent = mesh.get_bounds().box_extent
# The blade runs along the sword's local +Y; aim just short of the tip.
TIP_LOCAL = unreal.Vector(0.0, extent.y * 0.92, 0.0)


def tip_speed_curve(sequence, samples=160):
    length = sequence.get_play_length()
    poses = []
    for i in range(samples + 1):
        t = length * i / samples
        hand = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'hand_r', t, False)
        poses.append((t, (hand * offset).transform_location(TIP_LOCAL)))
    curve = []
    for i in range(1, len(poses)):
        dt = poses[i][0] - poses[i - 1][0]
        if dt <= 0:
            continue
        curve.append((poses[i][0], (poses[i][1] - poses[i - 1][1]).length() / dt))
    return length, curve


def derive_window(length, curve, threshold=0.35, min_duration=0.15):
    peak = max(s for _, s in curve)
    hot = [t for t, s in curve if s >= peak * threshold]
    # Keep the contiguous run around the peak, so a second swing cannot widen the window.
    peak_t = max(curve, key=lambda p: p[1])[0]
    start = end = peak_t
    for t, s in curve:
        if s < peak * threshold:
            continue
        if t <= peak_t:
            start = min(start, t)
        if t >= peak_t:
            end = max(end, t)
    duration = max(end - start, min_duration)
    start = max(0.02, start)
    duration = min(duration, length - start - 0.02)
    return round(start, 3), round(duration, 3), round(peak, 1), round(peak_t, 3)


report = {'tip_local': [TIP_LOCAL.x, TIP_LOCAL.y, TIP_LOCAL.z], 'combo01': {}, 'combo02': {}}
for i in range(1, 5):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_{str(i).zfill(2)}_Seq')
    length, curve = tip_speed_curve(seq)
    start, duration, peak, peak_t = derive_window(length, curve)
    authored = AUTHORED[f'01_{i}']
    report['combo01'][f'01_{i}'] = {
        'length': round(length, 3),
        'derived_start': start, 'derived_duration': duration, 'derived_end': round(start + duration, 3),
        'authored_start': authored[0], 'authored_end': round(authored[0] + authored[1], 3),
        'peak_speed': peak, 'peak_time': peak_t,
        'start_delta': round(start - authored[0], 3),
        'end_delta': round(start + duration - (authored[0] + authored[1]), 3),
    }

for i in range(1, 5):
    seq = unreal.load_asset(f'{SRC}/02_Combo_Attack_02/Combo_Attack_02_{str(i).zfill(2)}_Seq')
    length, curve = tip_speed_curve(seq)
    start, duration, peak, peak_t = derive_window(length, curve)
    report['combo02'][f'02_{i}'] = {
        'source': seq.get_path_name(),
        'length': round(length, 3),
        'derived_start': start, 'derived_duration': duration, 'derived_end': round(start + duration, 3),
        'peak_speed': peak, 'peak_time': peak_t,
        'speed_curve': [[round(t, 3), round(s, 1)] for t, s in curve[::8]],
    }

Path(unreal.Paths.project_saved_dir(), 'ComboWindowTiming.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBO_WINDOW_TIMING_DONE')
