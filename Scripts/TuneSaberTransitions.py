"""Saber-only transition tuning. Preserve damage, notify timing, root tracks and skill rules."""
import json
from pathlib import Path
import unreal

ASSET = unreal.EditorAssetLibrary
LIB = unreal.AscendMeleeEditorLibrary
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert profile
report = {'attacks': [], 'skills': [], 'locomotion': []}
fields = ('montage', 'damage', 'damage_multiplier', 'play_rate', 'combo_transition_time',
          'hit_feedback_scale', 'blink_behind_locked_target', 'blink_behind_distance', 'blink_max_target_range')

def events(montage):
    return [(str(e.get_editor_property('notify_name')),
             unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),
             unreal.AnimationLibrary.get_anim_notify_event_duration(e))
            for e in unreal.AnimationLibrary.get_animation_notify_events(montage)]

def tune_montage(montage, blend_in, blend_out):
    before = events(montage)
    length = montage.get_play_length()
    assert LIB.configure_smooth_montage(montage, blend_in, blend_out)
    assert events(montage) == before and montage.get_play_length() == length
    assert ASSET.save_loaded_asset(montage, only_if_is_dirty=False)
    return before

for name, rates in [('light_attacks', [1.0, 1.0, .95, .95]),
                    ('heavy_attacks', [1.0, 1.0, 1.05, 1.0])]:
    stages = list(profile.get_editor_property(name))
    assert len(stages) == 4
    rebuilt = []
    for index, (stage, rate) in enumerate(zip(stages, rates)):
        copy = unreal.AscendMeleeAttack()
        for field in fields:
            copy.set_editor_property(field, stage.get_editor_property(field))
        montage = stage.get_editor_property('montage')
        assert 'Saber' in montage.get_path_name()
        blend_in = [.14, .16, .18, .18][index]
        blend_out = .24 if index == 3 else .20
        notifies = tune_montage(montage, blend_in, blend_out)
        copy.set_editor_property('play_rate', rate)
        rebuilt.append(copy)
        report['attacks'].append(dict(kind=name, stage=index+1, montage=montage.get_path_name(),
            rate_before=stage.get_editor_property('play_rate'), rate_after=rate,
            blend_in=blend_in, blend_out=blend_out, notifies=notifies))
    profile.set_editor_property(name, rebuilt)

# Make mode/start/stop transitions softer without delaying movement input.
profile.set_editor_property('locomotion_transition_blend_time', .20)
profile.set_editor_property('locomotion_transition_play_rate', .90)
profile.set_editor_property('combat_pose_blend_time', .24)

# Dodge has a distinct short entrance to preserve its immediate visual response.
dodge = profile.get_editor_property('dodge')
dodge.set_editor_property('blend_in_time', .08)
profile.set_editor_property('dodge', dodge)
for montage in dodge.get_editor_property('directional'):
    if montage:
        assert 'Saber' in montage.get_path_name()
        tune_montage(montage, .08, .16)
to_run = dodge.get_editor_property('to_run')
if to_run:
    assert 'Saber' in to_run.get_path_name()
    tune_montage(to_run, .12, .18)

for field in ['saber_skill1', 'saber_skill2', 'saber_ultimate']:
    skill = profile.get_editor_property(field)
    if not skill:
        continue
    for stage in skill.get_editor_property('stages'):
        montage = stage.get_editor_property('montage')
        assert 'Saber' in montage.get_path_name()
        tune_montage(montage, .14, .20)
        report['skills'].append(montage.get_path_name())

for name in ['BS_Saber_WalkRun', 'BS_Saber_RelaxedWalkRun']:
    blend = unreal.load_asset('/Game/Combat/Melee/Locomotion/' + name)
    assert blend
    before = blend.get_editor_property('target_weight_interpolation_speed_per_sec')
    # Weight smoothing preserves circular direction sampling; no yaw interpolation across +/-180.
    blend.set_editor_property('target_weight_interpolation_speed_per_sec', 6.0)
    assert ASSET.save_loaded_asset(blend, only_if_is_dirty=False)
    report['locomotion'].append(dict(asset=name, weight_speed_before=before, weight_speed_after=6.0))

bp = unreal.load_asset('/Game/Combat/Melee/Locomotion/ABP_Saber_Manny')
assert LIB.configure_smooth_locomotion(bp, .18)
assert ASSET.save_loaded_asset(bp, only_if_is_dirty=False)
assert ASSET.save_loaded_asset(profile, only_if_is_dirty=False)
for name, rates in [('light_attacks', [1., 1., .95, .95]), ('heavy_attacks', [1., 1., 1.05, 1.])]:
    for stage, rate in zip(profile.get_editor_property(name), rates):
        assert abs(stage.get_editor_property('play_rate') - rate) < 1e-5
Path(unreal.Paths.project_saved_dir(), 'SaberTransitionTuning.json').write_text(json.dumps(report, indent=2))
unreal.log('SABER_TRANSITIONS_TUNED')
