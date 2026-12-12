"""Split Saber light ordinal three into three button-gated montage slices."""
import json
from pathlib import Path
import unreal

lib = unreal.AscendMeleeEditorLibrary
assets = unreal.EditorAssetLibrary
anim = unreal.AnimationLibrary
profiles = ('/Game/Combat/Melee/Profiles/DA_Saber_Manny',
            '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
fields = ('damage', 'damage_multiplier', 'play_rate', 'combo_transition_time',
          'hit_feedback_scale', 'blink_behind_locked_target',
          'blink_behind_distance', 'blink_max_target_range')
report = []

for path in profiles:
    profile = unreal.load_asset(path)
    assert profile and len(profile.light_attacks) == len(profile.heavy_attacks) == 4
    original = profile.light_attacks[2].montage
    assert original and 'Light01_03' in original.get_name()
    base = original.get_path_name().split('.')[0]
    variants = []
    for suffix in ('B', 'C'):
        dest = base + '_' + suffix
        variant = unreal.load_asset(dest)
        if not variant:
            assert assets.duplicate_asset(base, dest), dest
            variant = unreal.load_asset(dest)
        assert variant
        variants.append(variant)
    montages = [original] + variants
    for montage, start, end in zip(montages, (0., .18, .38), (.18, .38, .58)):
        assert lib.configure_saber_light_strike_slice(montage, start, end, .015, .105), montage.get_path_name()
        # These clips are only 180-200 ms long. The source montage's 180/200 ms
        # blend times fade nearly the entire strike away in gameplay.
        for property_name in ('blend_in', 'blend_out'):
            blend = montage.get_editor_property(property_name)
            blend.set_editor_property('blend_time', .025)
            montage.set_editor_property(property_name, blend)
        assert abs(montage.get_play_length() - (end-start)) < .002
        assert montage.get_editor_property('blend_in').get_editor_property('blend_time') < .03
        assert montage.get_editor_property('blend_out').get_editor_property('blend_time') < .03
        events = list(anim.get_animation_notify_events(montage))
        assert sum(isinstance(e.notify_state_class, unreal.AscendMeleeWindow) for e in events) == 1
        assert sum(isinstance(e.notify_state_class, unreal.AscendWindOutputNotifyState) for e in events) == 1
        assert unreal.EditorLoadingAndSavingUtils.save_packages([montage.get_outer()], False)
    followups = []
    original_attack = profile.light_attacks[2]
    for montage in variants:
        attack = unreal.AscendMeleeAttack()
        for field in fields:
            attack.set_editor_property(field, original_attack.get_editor_property(field))
        attack.set_editor_property('montage', montage)
        followups.append(attack)
    profile.set_editor_property('light_third_follow_ups', followups)
    assert unreal.EditorLoadingAndSavingUtils.save_packages([profile.get_outer()], False)
    assert [x.montage for x in profile.light_third_follow_ups] == variants
    report.append({'profile': path, 'montages': [m.get_path_name() for m in montages],
                   'lengths': [m.get_play_length() for m in montages]})

out = Path(unreal.Paths.project_saved_dir(), 'SaberLightThirdPresses.json')
out.write_text(json.dumps(report, indent=2), encoding='utf-8')
print('SABER_LIGHT_THIRD_SPLIT', report)
