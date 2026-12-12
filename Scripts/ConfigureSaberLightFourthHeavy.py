"""Author the Combo04 branch without changing existing light/heavy attacks."""
import json
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
rows = json.loads((saved/'SaberLightFourthHeavyPrepared.json').read_text(encoding='utf-8'))
lib = unreal.AscendMeleeEditorLibrary
anim = unreal.AnimationLibrary
# Initial strike envelopes from 60 Hz component-space blade samples. The late
# flourish/recovery is deliberately outside the damage and combo gate.
WINDOWS = ((.035, .18), (.16, .37), (.08, .39), (.23, .42))
fields = ('damage', 'damage_multiplier', 'play_rate', 'hit_feedback_scale')
report = []
for profile_path in dict.fromkeys(row['profile'] for row in rows):
    profile = unreal.load_asset(profile_path)
    assert profile and profile.allow_mixed_combos
    before = str(profile.light_attacks), str(profile.heavy_attacks), str(profile.light_third_follow_ups)
    stages = []
    for row in (r for r in rows if r['profile']==profile_path):
        index = row['stage']-1
        montage = unreal.load_asset(row['montage'])
        start, end = WINDOWS[index]
        assert lib.set_melee_window(montage, start, end-start)
        # Keep the new branch responsive from its first, very early slash.
        assert lib.configure_smooth_montage(montage, .04 if index==0 else .08, .18)
        track = 'Branch Wind'
        if track in [str(n) for n in anim.get_animation_notify_track_names(montage)]:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        wind = anim.add_animation_notify_state_event(montage, track, start, end-start, unreal.AscendWindOutputNotifyState)
        previous_wind = [e.notify_state_class for e in anim.get_animation_notify_events(profile.heavy_attacks[index].montage)
                         if isinstance(e.notify_state_class, unreal.AscendWindOutputNotifyState)]
        if previous_wind:
            wind.set_editor_property('motor_profile', previous_wind[0].motor_profile)
        assert unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
        attack = unreal.AscendMeleeAttack()
        for field in fields:
            attack.set_editor_property(field, profile.heavy_attacks[index].get_editor_property(field))
        attack.set_editor_property('montage', montage)
        attack.set_editor_property('combo_transition_time', -1.)
        attack.set_editor_property('blink_behind_locked_target', False)
        suffix = '' if row['role']=='Manny' else '_'+row['role']
        flight = unreal.load_asset(f'/Game/Combat/Saber/FlyingBlade/DA_Saber_FlyingBlade_04_{index+1:02d}{suffix}') if index<3 else None
        if flight:
            attack.set_editor_property('flying_blade',flight)
            attack.set_editor_property('combo_transition_time',flight.catch_time)
            assert lib.set_melee_window(montage,flight.release_time,flight.catch_time-flight.release_time)
            anim.remove_animation_notify_events_by_track(montage,track)
            anim.add_animation_notify_state_event(montage,track,flight.release_time,flight.catch_time-flight.release_time,unreal.AscendWindOutputNotifyState)
            assert unreal.EditorAssetLibrary.save_loaded_asset(montage,False)
        stages.append(attack)
    assert len(stages)==4
    profile.set_editor_property('light_fourth_heavy_follow_ups', stages)
    assert before == (str(profile.light_attacks), str(profile.heavy_attacks), str(profile.light_third_follow_ups))
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile, False)
    report.append({'profile':profile_path,'montages':[a.montage.get_path_name() for a in stages],
                   'windows':[(a.flying_blade.release_time,a.flying_blade.catch_time) if a.flying_blade else WINDOWS[i] for i,a in enumerate(stages)]})
(saved/'SaberLightFourthHeavyConfiguration.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('SABER_LIGHT_FOURTH_HEAVY_CONFIGURED', len(report))
