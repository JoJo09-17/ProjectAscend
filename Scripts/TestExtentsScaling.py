"""决定性实验：验证 UV = 0.5 + (P-O)/Extents 这个模型。

若模型成立，把 WorldGridExtents 从 1000 缩到 500 / 250，
重心偏离 0.5 的量应当按 2x / 4x 放大：

    extents 1000 -> (0.5157, 0.4324)   基准
    extents  500 -> (0.5314, 0.3648)   预测
    extents  250 -> (0.5628, 0.2296)   预测

每次调用只跑一个档位（约 20 秒），结果累积到 Saved/BonfireExtents.json。

    动作读 Saved/BonfireExtents.txt：
        begin | end
        spawn <system> <x> <y> <z>
        level <extents>      清 RT -> 设 extents -> 等 14s -> 连读 3 次
        reset                清空累积结果
"""
import json
import time
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireExtents.txt')
result_file = Path(unreal.Paths.project_saved_dir(), 'BonfireExtents.json')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

BASE_UV = (0.5157, 0.4324)
BASE_EXTENTS = 1000.0
DELTA = ((BASE_UV[0] - 0.5) * BASE_EXTENTS, (BASE_UV[1] - 0.5) * BASE_EXTENTS)
SETTLE_SECONDS = 14.0
READS = 3

report = {'action': action}
if result_file.exists() and verb != 'reset':
    try:
        accumulated = json.loads(result_file.read_text())
    except ValueError:
        accumulated = {}
else:
    accumulated = {}
if not isinstance(accumulated, dict) or 'levels' not in accumulated:
    accumulated = {'model': 'UV = 0.5 + (P-O)/Extents',
                   'inferred_delta_cm': [round(v, 1) for v in DELTA],
                   'levels': []}


def rigs():
    world = editor.get_game_world()
    if not world:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))


def active_rt():
    for actor in rigs():
        rt = actor.get_active_render_target()
        if rt:
            return rt
    return None


def weigh():
    """读一次 B 通道：(总量, 重心U, 重心V, 覆盖率, 峰值)。"""
    world = editor.get_game_world()
    rt = active_rt()
    if not world or not rt:
        return None
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size, size)
    if not pixels:
        return None
    total = sx = sy = peak = 0.0
    nonzero = 0
    for index, color in enumerate(pixels):
        weight = abs(color.b)
        if weight > 1e-4:
            nonzero += 1
        peak = max(peak, weight)
        total += weight
        sx += weight * (index % size)
        sy += weight * (index // size)
    if total <= 1e-3:
        return (0.0, None, None, 0.0, 0.0)
    return (round(total, 3), round(sx / total / size, 4), round(sy / total / size, 4),
            round(nonzero / float(size * size), 4), round(peak, 5))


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
elif verb == 'reset':
    accumulated = {'model': 'UV = 0.5 + (P-O)/Extents',
                   'inferred_delta_cm': [round(v, 1) for v in DELTA],
                   'levels': []}
    report['reset'] = True
elif verb == 'level':
    level = float(parts[1])
    world = editor.get_game_world()
    rt = active_rt()
    entry = {'extents': level,
             'predicted_centroid': [round(0.5 + DELTA[0] / level, 4),
                                    round(0.5 + DELTA[1] / level, 4)],
             'rig_count': len(rigs())}
    if not rt or not world:
        entry['error'] = 'no rig / no render target'
    else:
        unreal.RenderingLibrary.clear_render_target2d(
            world, rt, unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
        for actor in rigs():
            capture = actor.get_component_by_class(unreal.NiagaraComponent)
            capture.set_variable_vec2('WorldGridExtents', unreal.Vector2D(level, level))
            capture.reinitialize_system()
            capture.activate(True)
        time.sleep(SETTLE_SECONDS)
        samples = []
        for _ in range(READS):
            s = weigh()
            if s:
                samples.append(s)
            time.sleep(1.0)
        entry['samples'] = samples
        if samples:
            totals = [s[0] for s in samples]
            us = [s[1] for s in samples if s[1] is not None]
            vs = [s[2] for s in samples if s[2] is not None]
            entry['stable'] = (max(totals) - min(totals)) < max(0.5, 0.02 * max(totals))
            if us and vs:
                entry['centroid'] = [round(sum(us) / len(us), 4), round(sum(vs) / len(vs), 4)]
                entry['centroid_spread'] = [round(max(us) - min(us), 4),
                                            round(max(vs) - min(vs), 4)]
                entry['error_vs_prediction'] = [
                    round(entry['centroid'][0] - entry['predicted_centroid'][0], 4),
                    round(entry['centroid'][1] - entry['predicted_centroid'][1], 4)]
    # 同档位重跑就替换，避免重复行
    accumulated['levels'] = [e for e in accumulated['levels']
                             if e.get('extents') != level] + [entry]
    accumulated['levels'].sort(key=lambda e: -e.get('extents', 0))
    report['entry'] = entry
else:
    report['samples'] = [weigh() for _ in range(READS)]

result_file.write_text(json.dumps(accumulated, indent=2))
report['accumulated_levels'] = accumulated['levels']
unreal.log('BONFIRE_EXTENTS ' + json.dumps(report))
