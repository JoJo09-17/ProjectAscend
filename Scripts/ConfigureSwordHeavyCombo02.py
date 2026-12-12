"""Assign the retargeted second combo to the Saber heavy chain on DA_Saber_Manny."""
import unreal, json
from pathlib import Path

root = '/Game/Combat/Melee'
profile = unreal.load_asset(root + '/Profiles/DA_Saber_Manny')
assert profile

# Heavy stages replace the legacy single heavy attack, which stays as the fallback.
# Damage climbs into the finisher. The chain first shipped at 0.85 to read as a committed swing,
# but that felt sluggish in play, so it now runs at the 1.15 cadence the legacy single heavy used.
STAGE_DAMAGE = [20.0, 24.0, 28.0, 36.0]
PLAY_RATE = 1.15
FEEDBACK_SCALE = 1.2

legacy = profile.get_editor_property('heavy_attack')
report = {
    'profile': profile.get_path_name(),
    'legacy_heavy': {
        'montage': legacy.get_editor_property('montage').get_path_name() if legacy.get_editor_property('montage') else None,
        'damage': legacy.get_editor_property('damage'),
        'play_rate': legacy.get_editor_property('play_rate'),
    },
    'heavy_attacks': [],
}
attacks = []
for i in range(1, 5):
    name = f'AM_Manny_Saber_Heavy_02_{str(i).zfill(2)}'
    montage = unreal.load_asset(f'{root}/Montages/{name}')
    assert montage, name
    attack = unreal.AscendMeleeAttack()
    attack.set_editor_property('montage', montage)
    attack.set_editor_property('damage', STAGE_DAMAGE[i - 1])
    attack.set_editor_property('damage_multiplier', 1.0)
    attack.set_editor_property('play_rate', PLAY_RATE)
    attack.set_editor_property('hit_feedback_scale', FEEDBACK_SCALE)
    attack.set_editor_property('blink_behind_locked_target', i == 4)
    attack.set_editor_property('blink_behind_distance', 110.0)
    attack.set_editor_property('blink_max_target_range', 1200.0)
    attacks.append(attack)
    report['heavy_attacks'].append({
        'montage': montage.get_path_name(),
        'length': round(montage.get_play_length(), 3),
        'damage': STAGE_DAMAGE[i - 1],
        'play_rate': PLAY_RATE,
        'hit_feedback_scale': FEEDBACK_SCALE,
        'windows': unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage),
        'slot': str(unreal.AscendMeleeEditorLibrary.get_montage_slot(montage)),
    })

profile.set_editor_property('heavy_attacks', attacks)
unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)

# Read the values back so the report proves what was persisted.
saved = profile.get_editor_property('heavy_attacks')
report['verified_count'] = len(saved)
report['verified_montages'] = [a.get_editor_property('montage').get_name() for a in saved]
report['verified_damage'] = [a.get_editor_property('damage') for a in saved]
Path(unreal.Paths.project_saved_dir(), 'SwordHeavyCombo02Profile.json').write_text(json.dumps(report, indent=2))
unreal.log('SWORD_HEAVY_COMBO_02_PROFILE_APPLIED')
