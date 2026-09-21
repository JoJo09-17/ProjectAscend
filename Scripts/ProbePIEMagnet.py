"""Drive the melee magnet inside PIE and report the distance actually closed.

The action is read from Saved/PieMagnetProbe.txt so the same script can be run repeatedly
while the editor keeps ticking between invocations.
"""
import unreal, json
from pathlib import Path

action = Path(unreal.Paths.project_saved_dir(), 'PieMagnetProbe.txt').read_text().strip()
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def describe(world, controller, pawn):
    info = {'world': world.get_name(), 'controller': controller.get_name() if controller else None}
    if not pawn:
        return info
    info['pawn'] = pawn.get_name()
    info['pawn_class'] = pawn.get_class().get_name()
    location = pawn.get_actor_location()
    info['pawn_location'] = [round(location.x, 1), round(location.y, 1), round(location.z, 1)]
    melee = pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
    profile = melee.get_editor_property('profile') if melee else None
    info['profile'] = profile.get_name() if profile else None
    if profile:
        info['magnet_range'] = profile.get_editor_property('melee_magnet_range')
        info['magnet_stop'] = profile.get_editor_property('melee_magnet_stop_distance')
        info['blade_length'] = profile.get_editor_property('blade_length')
        info['hit_half_width'] = profile.get_editor_property('hit_half_width')
    info['attacking'] = melee.is_attacking() if melee else None
    return info


if action == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif action == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
else:
    world = editor.get_game_world()
    report['in_pie'] = world is not None
    if world:
        unreal.SystemLibrary.execute_console_command(world, 'ascend.Combat.Debug 1')
        controller = unreal.GameplayStatics.get_player_controller(world, 0)
        pawn = controller.get_controlled_pawn() if controller else None
        characters = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendCharacterBase)
        report['characters'] = ['{}:{}'.format(entry.get_name(), entry.get_class().get_name()) for entry in characters]
        if action == 'possess_fighter':
            fighter = next((entry for entry in characters
                            if isinstance(entry, unreal.AscendCharacterBase)
                            and entry.get_class().get_name().startswith('BP_AscendFighter')), None)
            report['fighter_found'] = fighter.get_name() if fighter else None
            if fighter and controller:
                controller.possess(fighter)
                pawn = fighter
                report['possessed'] = fighter.get_name()
        report.update(describe(world, controller, pawn))
        enemies = [enemy for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnemyCharacter)
                   if not enemy.is_dead()]
        report['enemy_count'] = len(enemies)
        if pawn and enemies:
            origin = pawn.get_actor_location()
            nearest = min(enemies, key=lambda enemy: (enemy.get_actor_location() - origin).length())
            enemy_location = nearest.get_actor_location()
            report['nearest_enemy'] = nearest.get_name()
            report['distance'] = round((enemy_location - origin).length(), 1)
            if action == 'setup':
                # Stand 260 cm in front of the target at ground height: PIE can spawn the pawn in
                # mid-air (Play From Here), so the target's height is the one that has floor under it.
                spot = enemy_location + nearest.get_actor_forward_vector() * 260.0
                spot.z = enemy_location.z + 5.0
                pawn.set_actor_location(spot, False, True)
                pawn.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(spot, enemy_location), False)
                report['enemy_location'] = [round(enemy_location.x, 1), round(enemy_location.y, 1), round(enemy_location.z, 1)]
                report['distance_after_setup'] = round((enemy_location - spot).length(), 1)
                report['pawn_location_after_setup'] = [round(spot.x, 1), round(spot.y, 1), round(spot.z, 1)]
            elif action == 'swing':
                report['distance_before_swing'] = round((enemy_location - pawn.get_actor_location()).length(), 1)
                if controller:
                    controller.fire_light_attack()
                melee = pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
                report['attacking'] = melee.is_attacking() if melee else None
                report['damage_window_open'] = melee.is_damage_window_open() if melee else None
                report['distance_right_after_swing'] = round((enemy_location - pawn.get_actor_location()).length(), 1)
            elif action == 'shot':
                report['screenshot'] = 'requested'; unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, 'MagnetDebug.png')
            elif action == 'debug':
                unreal.SystemLibrary.execute_console_command(world, 'ascend.Combat.Debug 1')
                report['cvar_after_set'] = unreal.SystemLibrary.get_console_variable_int_value('ascend.Combat.Debug')
                if pawn:
                    melee = pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
                    report['locally_controlled'] = pawn.is_locally_controlled()
                    report['attacking'] = melee.is_attacking() if melee else None
                report['screenshot'] = 'requested'; unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, 'MagnetDebugIdle.png')
Path(unreal.Paths.project_saved_dir(), 'PieMagnetProbe.json').write_text(json.dumps(report, indent=2))
unreal.log('PIE_MAGNET_PROBE ' + json.dumps(report))
