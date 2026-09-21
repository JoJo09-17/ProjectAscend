"""Inspect the second purchased combo set and the current Saber attack configuration."""
import unreal, json
from pathlib import Path

root = '/Game/Combat/Melee'
src = '/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack'
report = {}

# Animation sampling helpers available to the editor scripting layer.
report['animation_library'] = sorted(n for n in dir(unreal.AnimationLibrary)
                                     if any(k in n.lower() for k in ('pose', 'frame', 'bone', 'sample', 'length')))
report['melee_editor_library'] = sorted(n for n in dir(unreal.AscendMeleeEditorLibrary) if not n.startswith('_'))

for set_name in ('01_Combo_Attack_01', '02_Combo_Attack_02'):
    for i in range(1, 5):
        asset = unreal.load_asset(f'{src}/{set_name}/Combo_Attack_{set_name[3:]}_{str(i).zfill(2)}_Seq')
        if not asset:
            report[f'{set_name}_{i}'] = None
            continue
        report[f'{set_name}_{i}'] = {
            'name': asset.get_name(),
            'path': asset.get_path_name(),
            'length': asset.get_play_length(),
            'skeleton': asset.get_editor_property('skeleton').get_name(),
            'root_motion': asset.get_editor_property('enable_root_motion'),
        }

profile = unreal.load_asset(root + '/Profiles/DA_Saber_Manny')
lights = profile.get_editor_property('light_attacks')
heavy = profile.get_editor_property('heavy_attack')
report['profile'] = profile.get_path_name()
report['light_attacks'] = [{
    'montage': a.get_editor_property('montage').get_name(),
    'damage': a.get_editor_property('damage'),
    'damage_multiplier': a.get_editor_property('damage_multiplier'),
    'play_rate': a.get_editor_property('play_rate'),
    'combo_transition_time': a.get_editor_property('combo_transition_time'),
    'hit_feedback_scale': a.get_editor_property('hit_feedback_scale'),
} for a in lights]
report['heavy_attack'] = {
    'montage': heavy.get_editor_property('montage').get_name() if heavy.get_editor_property('montage') else None,
    'damage': heavy.get_editor_property('damage'),
    'damage_multiplier': heavy.get_editor_property('damage_multiplier'),
    'play_rate': heavy.get_editor_property('play_rate'),
}
# Hit windows currently authored on the first combo, for reference when placing the new ones.
report['combo01_windows'] = {}
for name in ('AM_Manny_Saber_Combo_01_01', 'AM_Manny_Saber_Combo_01_02',
             'AM_Manny_Saber_Combo_01_03', 'AM_Manny_Saber_Combo_01_04'):
    m = unreal.load_asset(root + '/Montages/' + name)
    if m:
        report['combo01_windows'][name] = {
            'length': m.get_play_length(),
            'window_count': unreal.AscendMeleeEditorLibrary.get_melee_window_count(m),
        }

Path(unreal.Paths.project_saved_dir(), 'InspectSwordCombo02.json').write_text(json.dumps(report, indent=2))
unreal.log('INSPECT_SWORD_COMBO_02_DONE')
