"""干净的仪器：每次测量前重建实例、等 15 秒、连读 3 次取稳定值。

    python Scripts/BonfireInstrument.py

动作读 Saved/BonfireInstr.txt：
    begin | end
    spawn <system> <x> <y> <z>
    read <label>            连读 3 次，报告是否稳定
"""
import json
import time
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireInstr.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def rigs():
    world = editor.get_game_world()
    if not world:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))


def sample():
    """读一次 B 通道：返回 (总量, 重心U, 重心V, 覆盖率)。"""
    world = editor.get_game_world()
    rig = rigs()
    if not world or not rig:
        return None
    rt = rig[0].get_active_render_target()
    if not rt:
        return None
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size, size)
    if not pixels:
        return None
    total = sx = sy = 0.0
    nonzero = 0
    for index, color in enumerate(pixels):
        weight = abs(color.b)
        if weight > 1e-4:
            nonzero += 1
        total += weight
        sx += weight * (index % size)
        sy += weight * (index // size)
    if total <= 1e-3:
        return (0.0, None, None, 0.0)
    return (round(total, 2), round(sx / total / size, 4), round(sy / total / size, 4),
            round(nonzero / float(size * size), 4))


if verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
elif verb == 'spawn':
    world = editor.get_game_world()
    system = parts[1]
    location = ' '.join(parts[2:5])
    unreal.SystemLibrary.execute_console_command(
        world, 'ascend.FluidWriter.Spawn {} {}'.format(system, location))
    report['command'] = 'ascend.FluidWriter.Spawn {} {}'.format(system, location)
elif verb == 'shift':
    # 只平移 Capture 组件，不动宿主 actor —— 这样 Owner.Position（坐标系锚点）变了，
    # 但粒子仍由同一实例生成，可以用来判断坐标系锚点是否真的驱动写入位置。
    delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        before = capture.get_relative_location()
        capture.set_relative_location(before + delta, False, False)
        report['shifted_to'] = [round(v, 1) for v in (before + delta).to_tuple()]
        report['component_world'] = [round(v, 1) for v in
                                     capture.get_world_location().to_tuple()]
elif verb == 'rot':
    # 旋转 Capture 组件：如果 grid 坐标系的轴来自组件旋转，写入位置会随旋转变化
    yaw = float(parts[1])
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        capture.set_relative_rotation(unreal.Rotator(0.0, yaw, 0.0), False, False)
        report['yaw'] = yaw
        report['component_world_rot'] = [
            round(v, 1) for v in capture.get_world_rotation().to_tuple()]
elif verb == 'read':
    # 连读 3 次，间隔 1 秒，检查稳定性
    samples = []
    for _ in range(3):
        s = sample()
        if s:
            samples.append(s)
        time.sleep(1.0)
    report['label'] = parts[1] if len(parts) > 1 else ''
    report['samples'] = samples
    if samples:
        totals = [s[0] for s in samples]
        us = [s[1] for s in samples if s[1] is not None]
        vs = [s[2] for s in samples if s[2] is not None]
        report['stable'] = (max(totals) - min(totals)) < max(0.5, 0.02 * max(totals))
        if us and vs:
            report['centroid'] = [round(sum(us) / len(us), 4), round(sum(vs) / len(vs), 4)]
            report['centroid_spread'] = [round(max(us) - min(us), 4), round(max(vs) - min(vs), 4)]

Path(unreal.Paths.project_saved_dir(), 'BonfireInstr.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_INSTR ' + json.dumps(report))
