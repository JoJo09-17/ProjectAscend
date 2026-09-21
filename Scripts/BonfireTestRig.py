"""测试宿主第 3 版：用 C++ 的 AAscendFluidWriterTestActor 当宿主，它自己喂全部参数。

    python Scripts/RunEditorPython.py Scripts/BonfireTestRig.py

动作读 Saved/BonfireRig.txt：
    begin                        启动 PIE
    spawn <x> <y> <z> [system]   生成宿主（默认 NS_Bonfire）
    move <dx> <dy> <dz>          平移宿主
    read <label>                 读宿主自己的 RT 并报告各通道重心
    end                          结束 PIE
"""
import json
from pathlib import Path

import unreal

DEFAULT_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
TAG = 'FluidWriterTest'

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireRig.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def find_rig():
    world = editor.get_game_world()
    tag = unreal.Name(TAG)
    if not world:
        return None
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        if actor.actor_has_tag(tag):
            return actor
    return None


def weigh(actor, entry):
    world = editor.get_game_world()
    rt = actor.get_active_render_target()
    if not rt:
        entry['error'] = 'actor has no render target'
        return
    entry['rt'] = rt.get_path_name()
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
    world = editor.get_game_world()
    if not world:
        report['error'] = 'not in pie'
    elif verb == 'spawn':
        old = find_rig()
        if old:
            old.destroy_actor()
        location = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        system_path = parts[4] if len(parts) > 4 else DEFAULT_SYSTEM
        system = unreal.load_asset(system_path)
        report['system'] = system_path
        if not system:
            raise RuntimeError('system not found: ' + system_path)
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.AscendFluidWriterTestActor, location, unreal.Rotator())
        if not actor:
            raise RuntimeError('host actor did not spawn')
        actor.set_actor_label(TAG)
        actor.tags = [unreal.Name(TAG)]
        actor.set_editor_property('system', system)
        actor.apply_parameters()
        report['spawned_at'] = [round(v, 1) for v in (location.x, location.y, location.z)]
        report['actor'] = actor.get_name()
    elif verb == 'move':
        actor = find_rig()
        if actor:
            delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
            before = actor.get_actor_location()
            actor.set_actor_location(before + delta, False, True)
            report['moved_to'] = [round(v, 1) for v in (before + delta).to_tuple()]

    actor = find_rig()
    if actor:
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        report['host_location'] = [round(v, 1) for v in actor.get_actor_location().to_tuple()]
        report['host_asset'] = (capture.get_asset().get_name() if capture and capture.get_asset()
                                else None)
        report['capture_active'] = capture.is_active() if capture else None
        report['capture_visible'] = capture.is_visible() if capture else None
        weigh(actor, report)

Path(unreal.Paths.project_saved_dir(), 'BonfireRig.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_RIG ' + json.dumps(report))
