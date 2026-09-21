"""Drive PIE and inspect whatever the energy drop is currently drawing.

The action comes from Saved/PieOrbProbe.txt so the editor keeps ticking between invocations:
`begin`, `spawn [count]`, `read`, `end`.

    python Scripts/RunEditorPython.py Scripts/ProbeOrbRender.py
"""
import json
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'PieOrbProbe.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0]
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def describe(orb):
    location = orb.get_actor_location()
    mesh = orb.get_component_by_class(unreal.StaticMeshComponent)
    fx = orb.get_component_by_class(unreal.NiagaraComponent)
    entry = {
        'name': orb.get_name(),
        'at': [round(v, 1) for v in (location.x, location.y, location.z)],
        'uses_niagara': orb.uses_niagara_visual(),
        'consumed': orb.is_consumed(),
        'mesh_visible': mesh.is_visible() if mesh else None,
        'mesh_scale': round(mesh.get_editor_property('relative_scale3d').x, 3) if mesh else None,
        'fx_asset': fx.get_asset().get_name() if fx and fx.get_asset() else None,
        'fx_active': fx.is_active() if fx else None,
        'fx_visible': fx.is_visible() if fx else None,
        'fx_scale': round(fx.get_editor_property('relative_scale3d').x, 3) if fx else None,
    }
    if fx:
        try:
            origin, extent = unreal.SystemLibrary.get_component_bounds(fx)
            entry['fx_bounds_extent'] = [round(v, 1) for v in (extent.x, extent.y, extent.z)]
        except Exception:
            entry['fx_bounds_extent'] = 'unavailable'
    return entry


world = editor.get_game_world()
report['in_pie'] = world is not None

if verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
elif world:
    controller = unreal.GameplayStatics.get_player_controller(world, 0)
    pawn = controller.get_controlled_pawn() if controller else None
    report['pawn'] = pawn.get_name() if pawn else None
    report['orbs'] = [describe(orb) for orb in
                      unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnergyOrb)]
    if verb == 'spawn':
        count = parts[1] if len(parts) > 1 else '1'
        unreal.SystemLibrary.execute_console_command(world, 'ascend.Energy.SpawnOrb {} 260'.format(count))
        report['spawned_command'] = 'ascend.Energy.SpawnOrb {} 260'.format(count)

Path(unreal.Paths.project_saved_dir(), 'PieOrbProbe.json').write_text(json.dumps(report, indent=2))
unreal.log('PIE_ORB_PROBE ' + json.dumps(report))
