"""Tune the current Fighter role; keep damage, imported tracks, IK and other roles intact.

Run with Scripts/RunEditorPython.py after compiling the module.
Times are original montage seconds, sampled from the current retargeted animations.
"""
import json
from pathlib import Path
import unreal

assert '-nullrhi' not in unreal.SystemLibrary.get_command_line().lower()
player = unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Fighter')
combat = player.get_editor_property('combat_profile')
assert 'MuscularHornedGirl' in combat.get_path_name(), 'Review the active Fighter role before tuning'
camera_path = '/Game/Combat/Player/DA_Player3C_Fighter'
camera = unreal.load_asset(camera_path)
if not camera:
    camera = unreal.EditorAssetLibrary.duplicate_asset('/Game/Combat/Player/DA_Player3C', camera_path)
assert camera

def set_fields(obj, values):
    for name, value in values.items():
        obj.set_editor_property(name, value)

set_fields(player, dict(max_acceleration=3000., braking_deceleration_walking=2400.,
                       camera_arm_length=1250., Player3CProfile=camera))
set_fields(camera, dict(sprint_speed_multiplier=1.35, movement_follow_speed=12.,
                       fast_action_follow_speed=26., movement_max_lag=90., fast_action_max_lag=45.,
                       target_weight=.22, maximum_target_offset=100., framing_target_range=750.,
                       composition_response=6., sprint_fov_increase=5.))
set_fields(combat, dict(melee_magnet_range=300., melee_magnet_stop_distance=110.,
                       melee_magnet_dash_duration=.16, allow_mixed_combos=True))
# Keep the dodge's authored distance/play rate: shortening translation alone would slide the feet.
# start, end, chain, movement recovery, contact bones
timings = {
    'light_attacks': [(.10,.43,.49,.55,['hand_l','hand_r']),
                      (.12,.57,.62,.70,['hand_l','hand_r']),
                      (.35,.57,.64,.72,['hand_l','hand_r']),
                      (.08,.48,.53,.60,['hand_l','hand_r'])],
    'heavy_attacks': [(.30,.65,.73,.82,['foot_r']),
                      (.12,.34,.44,.52,['foot_l']),
                      (.17,.52,.63,.72,['foot_l','foot_r']),
                      (.23,.98,1.40,1.46,['foot_l','foot_r'])],
}
report = dict(player=player.get_path_name(), combat=combat.get_path_name(), camera=camera_path, attacks={})
for kind, rows in timings.items():
    attacks = list(combat.get_editor_property(kind))
    assert len(attacks) == len(rows)
    report['attacks'][kind] = []
    for attack, (start, end, chain, recovery, bones) in zip(attacks, rows):
        montage = attack.get_editor_property('montage')
        assert 0 <= start < end <= chain <= recovery < montage.get_play_length()
        set_fields(attack, dict(damage_bones=bones, combo_transition_time=chain,
                               movement_recovery_time=recovery, movement_recovery_blend_time=.12,
                               dodge_cancel_time=0.))
        assert unreal.AscendMeleeEditorLibrary.set_melee_window(montage,start,end-start)
        assert unreal.AscendMeleeEditorLibrary.configure_smooth_montage(montage,.08,.12)
        assert unreal.EditorAssetLibrary.save_loaded_asset(montage)
        windows = unreal.AscendMeleeEditorLibrary.get_melee_windows(montage)
        assert len(windows) == 1 and abs(windows[0].x-start) < .001 and abs(windows[0].y-end) < .001
        report['attacks'][kind].append(dict(montage=montage.get_path_name(), window=[start,end],
            chain=chain, recovery=recovery, bones=bones, damage=attack.get_editor_property('damage'),
            rate=attack.get_editor_property('play_rate')))
    combat.set_editor_property(kind, attacks)
for asset in [camera, combat, player]:
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset)
Path(unreal.Paths.project_saved_dir(),'Fighter3CAfter.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.log('FIGHTER_3C_CONFIGURED '+json.dumps(report))
