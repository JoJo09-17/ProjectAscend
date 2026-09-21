"""Drive the player's melee component inside PIE to reproduce the reported input loss.

The action name is read from Saved/PieCombatProbe.txt so the same script can be run
repeatedly while the editor keeps ticking between invocations.
"""
import unreal, json
from pathlib import Path

action = Path(unreal.Paths.project_saved_dir(), 'PieCombatProbe.txt').read_text().strip()
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}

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
        unreal.SystemLibrary.execute_console_command(world, 'ascend.Melee.ComboDebug 1')
        controller = unreal.GameplayStatics.get_player_controller(world, 0)
        pawn = controller.get_controlled_pawn() if controller else None
        melee = pawn.find_component_by_class(unreal.AscendMeleeCombatComponent) if pawn else None
        report['pawn'] = pawn.get_name() if pawn else None
        report['has_melee'] = melee is not None
        if melee:
            profile = melee.get_editor_property('profile')
            report['profile'] = profile.get_name() if profile else None
            report['attacking_before'] = melee.is_attacking()
            report['damage_window_open'] = melee.is_damage_window_open()
            if action == 'light':
                report['requested'] = melee.request_attack(False)
            elif action == 'heavy':
                report['requested'] = melee.request_attack(True)
            elif action == 'cancel':
                melee.cancel_attack()
            report['attacking_after'] = melee.is_attacking()

Path(unreal.Paths.project_saved_dir(), 'PieCombatProbe.json').write_text(json.dumps(report, indent=2))
unreal.log('PIE_COMBAT_PROBE ' + json.dumps(report))
