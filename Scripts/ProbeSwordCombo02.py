"""Probe the raw combo sources and the bone sampling API used to place hit windows."""
import unreal, json
from pathlib import Path

src = '/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack'
report = {'signatures': {}, 'sources': {}}
for fn in ('get_bone_pose_for_time', 'get_bone_poses_for_time', 'get_sequence_length'):
    f = getattr(unreal.AnimationLibrary, fn, None)
    report['signatures'][fn] = (f.__doc__ or '').strip() if f else None

for set_index in ('01', '02'):
    folder = f'{src}/{set_index}_Combo_Attack_{set_index}'
    for i in range(1, 5):
        path = f'{folder}/Combo_Attack_{set_index}_{str(i).zfill(2)}_Seq'
        asset = unreal.load_asset(path)
        report['sources'][f'{set_index}_{i}'] = None if not asset else {
            'path': asset.get_path_name(),
            'name': asset.get_name(),
            'length': asset.get_play_length(),
            'frames': unreal.AnimationLibrary.get_num_frames(asset),
            'skeleton': asset.get_editor_property('skeleton').get_name(),
            'root_motion': asset.get_editor_property('enable_root_motion'),
        }

# Prove bone sampling works on an already retargeted sequence.
seq = unreal.load_asset('/Game/Combat/Melee/Manny/SwordAttack01/Manny_Saber_Combo_Attack_01_01_Seq')
if seq:
    samples = []
    for step in range(6):
        t = seq.get_play_length() * step / 5.0
        pose = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'hand_r', t, False)
        samples.append([round(t, 3), [round(v, 2) for v in (pose.translation.x, pose.translation.y, pose.translation.z)]])
    report['hand_r_samples'] = samples
    report['hand_r_type'] = str(type(unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'hand_r', 0.0, False)))

Path(unreal.Paths.project_saved_dir(), 'ProbeSwordCombo02.json').write_text(json.dumps(report, indent=2))
unreal.log('PROBE_SWORD_COMBO_02_DONE')
