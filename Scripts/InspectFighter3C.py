"""Read-only audit of Fighter player, combat and animation tuning."""
import json,unreal
from pathlib import Path
assert '-nullrhi' not in unreal.SystemLibrary.get_command_line().lower()
def fields(obj,names):
    result={}
    for n in names:
        v=obj.get_editor_property(n)
        result[n]=v if isinstance(v,(str,int,float,bool)) else str(v)
    return result
profile=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Fighter')
combat=profile.get_editor_property('combat_profile')
three=profile.get_editor_property('Player3CProfile')
# Soft-object property spelling differs from Player3C component's plain profile property.
report={'player':fields(profile,['max_walk_speed','max_acceleration','braking_deceleration_walking','ground_friction','camera_arm_length','camera_fov','Player3CProfile']),
        'combat':fields(combat,['attack_speed_multiplier','allow_mixed_combos','melee_input_buffer_duration','melee_combo_reset_delay','melee_magnet_range','melee_magnet_stop_distance','melee_magnet_dash_duration']),
        'dodge':fields(combat.get_editor_property('dodge'),['speed','duration','play_rate']), 'attacks':{}}
if three: report['3c']=fields(three,['sprint_speed_multiplier','sprint_hold_delay','target_weight','maximum_target_offset','movement_follow_speed','fast_action_follow_speed'])
for kind in ['light_attacks','heavy_attacks']:
    rows=[]
    for attack in combat.get_editor_property(kind):
        row=fields(attack,['damage','play_rate','combo_transition_time','movement_recovery_time','movement_recovery_blend_time'])
        montage=attack.get_editor_property('montage')
        row.update(montage=montage.get_path_name(),length=montage.get_play_length())
        rows.append(row)
    report['attacks'][kind]=rows
Path(unreal.Paths.project_saved_dir(),'Fighter3CBefore.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
unreal.log('FIGHTER_3C_AUDIT '+json.dumps(report,ensure_ascii=False))

