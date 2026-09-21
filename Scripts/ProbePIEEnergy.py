"""Drive the elemental energy loop inside PIE: kill an enemy, then hold the absorb.

The action is read from Saved/PieEnergyProbe.txt so the script can be re-run while the editor keeps
ticking between invocations.
"""
import unreal, json
from pathlib import Path

action = Path(unreal.Paths.project_saved_dir(), 'PieEnergyProbe.txt').read_text().strip()
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def orb_report(world, origin):
    orbs = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnergyOrb)
    entries = []
    for orb in orbs:
        location = orb.get_actor_location()
        entries.append({'name': orb.get_name(), 'energy': orb.get_energy(),
                        'distance': round((location - origin).length(), 1)})
    return entries


def walk_widgets(widget, depth=0, out=None):
    """Depth-first walk of a live widget tree (panel children only)."""
    if out is None:
        out = []
    if widget is None or depth > 10:
        return out
    out.append(widget)
    if isinstance(widget, unreal.PanelWidget):
        for index in range(widget.get_children_count()):
            walk_widgets(widget.get_child_at(index), depth + 1, out)
    return out


def hud_report(world, controller):
    """Read the energy gauge the way the player sees it: the HUD widget and its progress bars."""
    info = {}
    try:
        widgets = unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.UserWidget, False)
    except Exception as error:
        return {'widget_lookup_error': str(error)}
    entries = []
    for widget in widgets:
        entry = {'name': widget.get_name(), 'class': widget.get_class().get_name()}
        if isinstance(widget, unreal.AscendAbilitySystemWidget):
            entry['gauge_current'] = widget.get_current_mana()
            entry['gauge_max'] = widget.get_max_mana()
            entry['health_current'] = widget.get_current_health()
        tree = None
        for field in ('WidgetTree', 'widget_tree'):
            try:
                tree = widget.get_editor_property(field)
                break
            except Exception:
                continue
        if tree is not None:
            nodes = walk_widgets(tree.get_editor_property('root_widget'))
            bars = [{'bar': node.get_name(), 'percent': round(node.get_percent(), 4)}
                    for node in nodes if isinstance(node, unreal.ProgressBar)]
            if bars:
                entry['progress_bars'] = bars
            entry['nodes'] = ['{}:{}'.format(node.get_name(), node.get_class().get_name()) for node in nodes]
        entries.append(entry)
    info['widgets'] = entries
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
        unreal.SystemLibrary.execute_console_command(world, 'ascend.Energy.Debug 1')
        controller = unreal.GameplayStatics.get_player_controller(world, 0)
        pawn = controller.get_controlled_pawn() if controller else None
        energy = pawn.get_component_by_class(unreal.AscendEnergyComponent) if pawn else None
        report['pawn'] = pawn.get_name() if pawn else None
        report['can_absorb'] = energy.get_editor_property('can_absorb_energy') if energy else None
        report['absorb_radius'] = energy.get_absorb_radius() if energy else None
        origin = pawn.get_actor_location() if pawn else unreal.Vector()
        report['orbs'] = orb_report(world, origin)
        report['absorbed'] = energy.get_absorbed_orb_count() if energy else None
        report['absorbing'] = energy.is_absorbing() if energy else None
        report['hud'] = hud_report(world, controller)

        enemies = [enemy for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnemyCharacter)
                   if not enemy.is_dead()]
        report['live_enemies'] = len(enemies)
        if action == 'kill' and pawn and enemies:
            origin = pawn.get_actor_location()
            victim = min(enemies, key=lambda enemy: (enemy.get_actor_location() - origin).length())
            report['victim'] = victim.get_name()
            report['victim_drop_flag'] = victim.get_component_by_class(unreal.AscendEnergyComponent).get_editor_property('drops_energy_on_death')
            victim.die()
            report['victim_dead'] = victim.is_dead()
        elif action == 'stand_next_to_orbs' and pawn:
            # Stand on the newest drop so the absorb radius covers it.
            orbs = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnergyOrb)
            if orbs:
                spot = orbs[-1].get_actor_location()
                # Stand where the orb is, at the orb's height: the orb sits on the floor.
                pawn.set_actor_location(spot + unreal.Vector(0.0, 0.0, 10.0), False, True)
                report['stood_at'] = [round(spot.x, 1), round(spot.y, 1), round(spot.z, 1)]
        elif action in ('absorb_on', 'absorb_off') and energy:
            energy.set_absorbing(action == 'absorb_on')
            report['absorbing_after'] = energy.is_absorbing()
        elif action == 'shot':
            report['screenshot'] = 'requested'
            unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, 'EnergyOrbs.png')
Path(unreal.Paths.project_saved_dir(), 'PieEnergyProbe.json').write_text(json.dumps(report, indent=2))
unreal.log('PIE_ENERGY_PROBE ' + json.dumps(report))
