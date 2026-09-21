"""Compare blade-tip speed curves with and without root motion against the authored window."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Melee'
profile = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
mesh = attachment.get_editor_property('static_mesh')
extent = mesh.get_bounds().box_extent
TIP = unreal.Vector(0.0, extent.y * 0.92, 0.0)

report = {'tip_y': extent.y * 0.92, 'series': {}}
for i in (1, 2):
    seq = unreal.load_asset(f'{ROOT}/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_{str(i).zfill(2)}_Seq')
    length = seq.get_play_length()
    samples = 120
    for mode in (False, True):
        pts = []
        for k in range(samples + 1):
            t = length * k / samples
            hand = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'hand_r', t, mode)
            pts.append((t, (hand * offset).transform_location(TIP)))
        curve = []
        for k in range(1, len(pts)):
            dt = pts[k][0] - pts[k - 1][0]
            curve.append((round(pts[k][0], 3), round((pts[k][1] - pts[k - 1][1]).length() / dt, 1)))
        key = f'01_{i}_rootmotion_{int(mode)}'
        peak = max(curve, key=lambda p: p[1])
        report['series'][key] = {
            'length': round(length, 3),
            'peak': peak,
            'curve': curve[::4],
        }
Path(unreal.Paths.project_saved_dir(), 'ComboWindowDiagnostic.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBO_WINDOW_DIAGNOSTIC_DONE')
