"""在 PIE 里对拍两种模块：用 ascend.FluidWriter.Spawn 生成宿主，移动它，读 RT 重心。

    python Scripts/RunEditorPython.py Scripts/CompareBonfireWriters.py

动作读 Saved/BonfireCompare.txt：
    begin | spawn <system> [x y z] | move <dx> <dy> <dz> | read <label> | end

判据：把宿主沿世界 X 平移，RT 里 B 通道重心是否跟着动。
原版（枢轴 = Engine.Owner.Position）应当纹丝不动；fork 版应当跟着走。
"""
import json
from pathlib import Path

import unreal

DEFAULT_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireCompare.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def world_and_rigs():
    world = editor.get_game_world()
    if not world:
        return None, []
    rigs = list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))
    return world, rigs


def weigh(actor, entry):
    world = editor.get_game_world()
    rt = actor.get_active_render_target()
    if not rt:
        entry['error'] = 'no render target'
        return
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size_x, size_y)
    if not pixels:
        entry['error'] = 'readback empty'
        return
    for name, weight_of in (('b', lambda c: abs(c.b)),
                            ('rgb', lambda c: abs(c.r) + abs(c.g) + abs(c.b))):
        total = 0.0
        sx = 0.0
        sy = 0.0
        peak = 0.0
        nonzero = 0
        for index, color in enumerate(pixels):
            weight = weight_of(color)
            if weight > 1e-4:
                nonzero += 1
            peak = max(peak, weight)
            total += weight
            sx += weight * (index % size_x)
            sy += weight * (index // size_x)
        entry['{}_total'.format(name)] = round(total, 3)
        entry['{}_peak'.format(name)] = round(peak, 5)
        # 一个粒子应该只写一小块；若"重心在中心"其实是整屏均匀，那就说明写的是全屏而不是点。
        entry['{}_coverage'.format(name)] = round(nonzero / float(size_x * size_y), 4)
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
    world, rigs = world_and_rigs()
    report['in_pie'] = world is not None
    if verb == 'spawn':
        system_path = parts[1] if len(parts) > 1 else DEFAULT_SYSTEM
        location = [parts[2], parts[3], parts[4]] if len(parts) >= 5 else ['2090', '2250', '230']
        command = 'ascend.FluidWriter.Spawn {} {} {} {}'.format(system_path, *location)
        unreal.SystemLibrary.execute_console_command(world, command)
        report['command'] = command
        report['spawned'] = 'requested'
    elif verb == 'move' and rigs:
        delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        for actor in rigs:
            before = actor.get_actor_location()
            actor.set_actor_location(before + delta, False, True)
            report.setdefault('moved', []).append(
                [round(v, 1) for v in (before + delta).to_tuple()])
    elif verb == 'offset' and rigs:
        # 运行时驱动 User.BonfireOffset —— 用户的真实用法（投射物每帧喂世界坐标）
        value = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        for actor in rigs:
            capture = actor.get_component_by_class(unreal.NiagaraComponent)
            capture.set_variable_vec3('BonfireOffset', value)
            report.setdefault('offset', []).append([value.x, value.y, value.z])
    elif verb == 'extents' and rigs:
        # 改 grid 的世界覆盖范围：若 UV 跟着变，说明坐标系确实挂在发射器变换上
        extents = unreal.Vector2D(float(parts[1]), float(parts[2]))
        for actor in rigs:
            capture = actor.get_component_by_class(unreal.NiagaraComponent)
            capture.set_variable_vec2('WorldGridExtents', extents)
            capture.reinitialize_system()
            capture.activate(True)
            report.setdefault('extents', []).append([extents.x, extents.y])
    elif verb == 'shift' and rigs:
        # 只平移 Capture 组件（= 同时平移 owner 与 grid 锚点），宿主本身不动
        delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        for actor in rigs:
            capture = actor.get_component_by_class(unreal.NiagaraComponent)
            before = capture.get_relative_location()
            capture.set_relative_location(before + delta, False, False)
            report.setdefault('shifted', []).append(
                [round(v, 1) for v in (before + delta).to_tuple()])

    _, rigs = world_and_rigs()
    report['rig_count'] = len(rigs)
    for actor in rigs:
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        entry = {
            'actor': actor.get_name(),
            'asset': capture.get_asset().get_name() if capture and capture.get_asset() else None,
            'location': [round(v, 1) for v in actor.get_actor_location().to_tuple()],
            'active': capture.is_active() if capture else None,
        }
        if capture:
            try:
                bounds = unreal.SystemLibrary.get_component_bounds(capture)
                entry['bounds'] = str(bounds)[:120]
            except Exception:
                entry['bounds'] = 'ERR'
        weigh(actor, entry)
        report.setdefault('rigs', []).append(entry)

Path(unreal.Paths.project_saved_dir(), 'BonfireCompare.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_COMPARE ' + json.dumps(report))
