"""Read-only inventory for migrating Saber light/heavy combo animation sources."""
import json
from pathlib import Path

import unreal

base = '/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02'
groups = [
    ('light', '02_Combo_Attack_02', 'AS_Combo_Attack_02'),
    ('heavy', '05_Combo_Attack_05', 'AS_Combo_Attack_05'),
]
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert profile
report = {'profile': profile.get_path_name(), 'chains': {}, 'retargeters': {}}
for kind, folder, prefix in groups:
    rows = []
    for index in range(1, 5):
        path = f'{base}/{folder}/{prefix}_{index:02d}_V02_Seq'
        seq = unreal.load_asset(path)
        assert seq, path
        skeleton = seq.get_editor_property('skeleton')
        rows.append({
            'path': seq.get_path_name(),
            'skeleton': skeleton.get_path_name(),
            'length': seq.get_play_length(),
            'root_motion': seq.get_editor_property('enable_root_motion'),
            'ik_foot_l': str(unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'ik_foot_l', 0, False)),
        })
    stages = profile.get_editor_property('light_attacks' if kind == 'light' else 'heavy_attacks')
    old = []
    for stage in stages:
        montage = stage.get_editor_property('montage')
        old.append({
            'montage': montage.get_path_name(),
            'skeleton': montage.get_editor_property('skeleton').get_path_name(),
            'length': montage.get_play_length(),
            'hit_windows': unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage),
            'blink_notifies': unreal.AscendMeleeEditorLibrary.get_melee_blink_notify_count(montage),
            'notify_events': [
                {'name': str(n.get_editor_property('notify_name')),
                 'time': unreal.AnimationLibrary.get_anim_notify_event_trigger_time(n),
                 'duration': unreal.AnimationLibrary.get_anim_notify_event_duration(n)}
                for n in unreal.AnimationLibrary.get_animation_notify_events(montage)],
            'damage': stage.get_editor_property('damage'),
            'play_rate': stage.get_editor_property('play_rate'),
            'transition': stage.get_editor_property('combo_transition_time'),
        })
    report['chains'][kind] = {'source': rows, 'current': old}
for path in ['/Game/Combat/Melee/Rigs/RTG_Sword_Manny', '/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequins/Rigs/RTG_Mannequin']:
    asset = unreal.load_asset(path)
    report['retargeters'][path] = asset.get_class().get_name() if asset else None
Path(unreal.Paths.project_saved_dir(), 'KatanaComboInspection.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_COMBO_INSPECTION_COMPLETE')
