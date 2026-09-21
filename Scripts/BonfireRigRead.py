"""PIE 里读/移动已放置的测试宿主，量它写进自己 RT 的密度重心。

    python Scripts/RunEditorPython.py Scripts/BonfireRigRead.py

动作读 Saved/BonfireRig.txt：begin | read <label> | move <dx> <dy> <dz> | end
"""
import json
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireRig.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def find_rigs():
    world = editor.get_game_world()
    if not world:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))


def weigh(actor, entry):
    world = editor.get_game_world()
    rt = actor.get_active_render_target()
    if not rt:
        entry['error'] = 'no render target'
        return
    entry['rt_is_runtime'] = rt.get_outer().get_name() if rt.get_outer() else None
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size_x, size_y)
    if not pixels:
        entry['error'] = 'readback empty'
        return
    for name, weight_of in (('b', lambda c: abs(c.b)), ('a', lambda c: abs(c.a)),
                            ('rgb', lambda c: abs(c.r) + abs(c.g) + abs(c.b))):
        total = 0.0
        sx = 0.0
        sy = 0.0
        peak = 0.0
        for index, color in enumerate(pixels):
            weight = weight_of(color)
            peak = max(peak, weight)
            total += weight
            sx += weight * (index % size_x)
            sy += weight * (index // size_x)
        entry['{}_total'.format(name)] = round(total, 3)
        entry['{}_peak'.format(name)] = round(peak, 5)
        entry['{}_centroid'.format(name)] = (
            [round(sx / total / size_x, 4), round(sy / total / size_y, 4)] if total > 1e-3 else None)


if verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
else:
    rigs = find_rigs()
    report['rig_count'] = len(rigs)
    for actor in rigs:
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        entry = {
            'actor': actor.get_name(),
            'location': [round(v, 1) for v in actor.get_actor_location().to_tuple()],
            'asset': capture.get_asset().get_name() if capture and capture.get_asset() else None,
            'active': capture.is_active() if capture else None,
        }
        if capture:
            try:
                bounds = unreal.SystemLibrary.get_component_bounds(capture)
                entry['bounds'] = str(bounds)[:150]
            except Exception as error:
                entry['bounds'] = 'ERR {}'.format(type(error).__name__)
        weigh(actor, entry)
        report.setdefault('rigs', []).append(entry)
        if verb == 'move':
            delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
            before = actor.get_actor_location()
            actor.set_actor_location(before + delta, False, True)
            entry['moved_to'] = [round(v, 1) for v in (before + delta).to_tuple()]

Path(unreal.Paths.project_saved_dir(), 'BonfireRigRead.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_RIG_READ ' + json.dumps(report))
