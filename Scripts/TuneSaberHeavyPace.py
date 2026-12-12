"""Retune the Saber heavy chain's playback rate only.

Kept surgical on purpose: it touches nothing but `play_rate`, so hand-tuned damage, feedback
scaling and combo windows in DA_Saber_Manny survive a re-run.

The stage array is rebuilt from fresh struct instances instead of edited in place: the structs
handed out by get_editor_property are copies, so writing to one of those is silently dropped.
"""
import unreal, json
from pathlib import Path

PROFILE_PATH = '/Game/Combat/Melee/Profiles/DA_Saber_Manny'
PLAY_RATE = 1.15  # the cadence the legacy single heavy used; the chain was authored at 0.85.

profile = unreal.load_asset(PROFILE_PATH)
assert profile, PROFILE_PATH
stages = profile.get_editor_property('heavy_attacks')
assert len(stages) == 4, len(stages)

rebuilt = []
report = {'profile': profile.get_path_name(), 'target_play_rate': PLAY_RATE, 'stages': []}
for index, attack in enumerate(stages):
    montage = attack.get_editor_property('montage')
    assert montage, index
    copy = unreal.AscendMeleeAttack()
    copy.set_editor_property('montage', montage)
    copy.set_editor_property('damage', attack.get_editor_property('damage'))
    copy.set_editor_property('damage_multiplier', attack.get_editor_property('damage_multiplier'))
    copy.set_editor_property('play_rate', PLAY_RATE)
    copy.set_editor_property('combo_transition_time', attack.get_editor_property('combo_transition_time'))
    copy.set_editor_property('hit_feedback_scale', attack.get_editor_property('hit_feedback_scale'))
    copy.set_editor_property('blink_behind_locked_target', attack.get_editor_property('blink_behind_locked_target'))
    copy.set_editor_property('blink_behind_distance', attack.get_editor_property('blink_behind_distance'))
    copy.set_editor_property('blink_max_target_range', attack.get_editor_property('blink_max_target_range'))
    rebuilt.append(copy)
    report['stages'].append({
        'montage': montage.get_name(),
        'play_rate_before': attack.get_editor_property('play_rate'),
        'play_rate': PLAY_RATE,
        'damage': copy.get_editor_property('damage'),
        'hit_feedback_scale': copy.get_editor_property('hit_feedback_scale'),
        'length': round(montage.get_play_length(), 3),
    })

profile.modify()
profile.set_editor_property('heavy_attacks', rebuilt)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False), 'save failed'

# Read back from the saved asset. float32 storage means an exact == against a Python double never
# holds, so the check is tolerant.
saved = unreal.load_asset(PROFILE_PATH)
confirmed = [attack.get_editor_property('play_rate') for attack in saved.get_editor_property('heavy_attacks')]
assert len(confirmed) == 4, confirmed
assert all(abs(rate - PLAY_RATE) < 1e-4 for rate in confirmed), confirmed
report['confirmed_play_rates'] = confirmed
report['legacy_heavy_play_rate'] = saved.get_editor_property('heavy_attack').get_editor_property('play_rate')
report['attack_speed_multiplier'] = saved.get_editor_property('attack_speed_multiplier')
report['status'] = 'complete'

Path(unreal.Paths.project_saved_dir(), 'SaberHeavyPace.json').write_text(json.dumps(report, indent=2))
for stage in report['stages']:
    print('{}: play_rate {} -> {} (length {} s, damage {})'.format(
        stage['montage'], stage['play_rate_before'], stage['play_rate'], stage['length'], stage['damage']))
unreal.log('SABER_HEAVY_PACE_APPLIED')
