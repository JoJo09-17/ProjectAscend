"""Measure pelvis travel on the Fighter's clips: in-place clips must not drift horizontally."""
import unreal, json
from pathlib import Path

MANNY = '/Game/Combat/Fighter/Manny'
families = {
    'dodge': ['Fighter_Dodge_Front_Seq', 'Fighter_Dodge_Back_Seq', 'Fighter_Dodge_L_Seq', 'Fighter_Dodge_R_Seq',
              'Fighter_Dodge_Front_L_45_Seq', 'Fighter_Dodge_Back_R_45_Seq'],
    'dodge_to_run': ['Fighter_Dodge_to_Run_F_Seq'],
    'jump': ['Fighter_Jump_0_Start_Seq', 'Fighter_Jump_0_Loop_Seq', 'Fighter_Jump_0_End_Seq'],
    'hit': ['Fighter_Hit_F_Seq', 'Fighter_Hit_B_Seq'],
    'locomotion': ['Fighter_Walk_Combat_F_0_Loop_IP_Seq', 'Fighter_Run_Combat_F_0_Loop_IP_Seq', 'Fighter_Idle_Combat_Seq'],
    'attack': ['Fighter_combo_05-1_Seq', 'Fighter_Combo_02-1_Seq'],
}
report = {}
for family, names in families.items():
    report[family] = {}
    for name in names:
        sequence = unreal.load_asset(f'{MANNY}/{name}')
        if not sequence:
            report[family][name] = None
            continue
        length = sequence.get_play_length()
        samples = []
        for step in range(5):
            t = length * step / 4
            pose = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'pelvis', t, False)
            samples.append((round(t, 3), [round(v, 1) for v in (pose.translation.x, pose.translation.y, pose.translation.z)]))
        start = samples[0][1]
        horizontal = [round(((p[1][0] - start[0]) ** 2 + (p[1][1] - start[1]) ** 2) ** .5, 1) for p in samples]
        report[family][name] = {
            'length': round(length, 3),
            'root_motion': sequence.get_editor_property('enable_root_motion'),
            'force_root_lock': sequence.get_editor_property('force_root_lock'),
            'pelvis_samples': samples,
            'horizontal_travel_cm': horizontal,
            'max_travel_cm': max(horizontal),
        }

Path(unreal.Paths.project_saved_dir(), 'FighterPelvisTravel.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_PELVIS_TRAVEL_DONE')
