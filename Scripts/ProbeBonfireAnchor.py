"""Weigh where the character's Ninja flame lands in RT_Bonfire, then move the character and weigh again.

This answers whether the capture write frame is anchored to the panel's world position: if the
character teleports around the map and the flame keeps landing on the same UV, the write is
frame-relative, not world-anchored.

    python Scripts/RunEditorPython.py Scripts/ProbeBonfireAnchor.py

Action comes from Saved/BonfireAnchor.txt: begin | read <label> | move <x> <y> <z> | end
"""
import json
import math
from pathlib import Path

import unreal

RT_PATH = ('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
           'RenderTargetsNinjaInput/RT_Bonfire')
SYSTEM_NAME = 'NS_Bonfire'

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireAnchor.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0]

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}
world = editor.get_game_world()
report['in_pie'] = world is not None


def find_flame_components():
    """The character's fluid capture component: a Niagara component running NS_Bonfire."""
    found = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if asset and SYSTEM_NAME in asset.get_name():
                found.append((actor, component))
    return found


def weigh(entry):
    rt = unreal.load_asset(RT_PATH)
    if not rt or not world:
        entry['error'] = 'no rt or no pie world'
        return
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    entry['rt'] = '{}x{}'.format(size_x, size_y)
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size_x, size_y)
    if not pixels:
        entry['error'] = 'readback returned nothing (RT may be flagged CPU-unreadable)'
        return

    # Weigh every channel separately: the write may land in B (density) or be alpha-weighted
    # (MultRGBbyAlpha), and the RG velocity is bias-encoded so it is only useful as a cross-check.
    channels = {'r': lambda c: abs(c.r), 'g': lambda c: abs(c.g),
                'b': lambda c: abs(c.b), 'a': lambda c: abs(c.a),
                'rgb': lambda c: abs(c.r) + abs(c.g) + abs(c.b)}
    for name, weight_of in channels.items():
        total = 0.0
        sum_x = 0.0
        sum_y = 0.0
        peak = 0.0
        for index, color in enumerate(pixels):
            weight = weight_of(color)
            peak = max(peak, weight)
            total += weight
            sum_x += weight * (index % size_x)
            sum_y += weight * (index // size_x)
        entry['{}_total'.format(name)] = round(total, 3)
        entry['{}_peak'.format(name)] = round(peak, 5)
        if total > 1e-3:
            entry['{}_centroid_uv'.format(name)] = [round(sum_x / total / size_x, 4),
                                                    round(sum_y / total / size_y, 4)]
        else:
            entry['{}_centroid_uv'.format(name)] = None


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
    flames = find_flame_components()
    report['pawn'] = pawn.get_name() if pawn else None
    report['pawn_location'] = [round(v, 1) for v in pawn.get_actor_location().to_tuple()] if pawn else None
    report['flame_components'] = [
        {'actor': actor.get_name(), 'component': component.get_name(),
         'asset': component.get_asset().get_name(),
         'active': component.is_active(),
         'world_location': [round(v, 1) for v in component.get_world_location().to_tuple()]}
        for actor, component in flames]

    if verb == 'move' and pawn and len(parts) >= 4:
        delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        before = pawn.get_actor_location()
        pawn.set_actor_location(before + delta, False, True)
        report['moved'] = {'from': [round(v, 1) for v in before.to_tuple()],
                           'to': [round(v, 1) for v in (before + delta).to_tuple()]}

    weigh(report)

Path(unreal.Paths.project_saved_dir(), 'BonfireAnchor.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_ANCHOR ' + json.dumps(report))
