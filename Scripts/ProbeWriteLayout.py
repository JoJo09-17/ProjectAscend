"""写入布局探针：8x8 质量分布图，直接看光斑落在哪。

比单个重心信息量大得多：能同时看到"旧光斑 + 新光斑"两个团。

    动作读 Saved/BonfireLayout.txt：
        begin | end
        spawn <system> <x> <y> <z>
        layout <label>              只读，报告总量/重心/覆盖/峰值 + 8x8 分布
        extents <x> <y>             只设用户参数（不清 RT、不 reinit）
        clear                       只清 RT
        reinit                      只 reinit + activate
"""
import json
import time
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireLayout.txt')
action = action_file.read_text().strip() if action_file.exists() else 'layout'
parts = action.split()
verb = parts[0] if parts else 'layout'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}
GRID = 8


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


def layout():
    world = editor.get_game_world()
    rt = active_rt()
    if not world or not rt:
        return {'error': 'no rig / no render target'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        world, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty'}
    total = sx = sy = peak = 0.0
    nonzero = 0
    cells = [[0.0] * GRID for _ in range(GRID)]
    # 写入像素上的 RGBA 均值 —— RG 是偏置编码速度 v*0.5+0.5，静止粒子应≈0.5
    acc_r = acc_g = acc_a = 0.0
    min_b = 1e9
    max_b = -1e9
    for index, color in enumerate(pixels):
        weight = abs(color.b)
        x = index % size
        y = index // size
        if weight > 1e-4:
            nonzero += 1
            acc_r += color.r
            acc_g += color.g
            acc_a += color.a
            min_b = min(min_b, color.b)
            max_b = max(max_b, color.b)
        peak = max(peak, weight)
        total += weight
        sx += weight * x
        sy += weight * y
        cells[min(GRID - 1, y * GRID // size)][min(GRID - 1, x * GRID // size)] += weight
    out = {
        'total': round(total, 3),
        'coverage': round(nonzero / float(size * size), 4),
        'peak': round(peak, 5),
        'rt': [size, size],
    }
    if nonzero:
        out['mean_rgb_over_written'] = [round(acc_r / nonzero, 4), round(acc_g / nonzero, 4)]
        out['mean_a_over_written'] = round(acc_a / nonzero, 4)
        out['b_range'] = [round(min_b, 4), round(max_b, 4)]
        # 速度解码：v = (rg - 0.5) * 2
        out['decoded_velocity_xz'] = [round((acc_r / nonzero - 0.5) * 2.0, 4),
                                      round((acc_g / nonzero - 0.5) * 2.0, 4)]
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
        top = max(max(row) for row in cells) or 1.0
        # 每格占总量百分比，方便直接看团块位置
        out['mass_pct'] = [[round(100.0 * v / total, 1) for v in row] for row in cells]
        out['hot_cells'] = sorted(
            [{'row': r, 'col': c, 'pct': round(100.0 * cells[r][c] / total, 1)}
             for r in range(GRID) for c in range(GRID) if cells[r][c] > 0.05 * top],
            key=lambda e: -e['pct'])[:6]
    else:
        out['centroid'] = None
        out['mass_pct'] = [[0.0] * GRID for _ in range(GRID)]
        out['hot_cells'] = []
    return out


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
elif verb == 'extents':
    value = unreal.Vector2D(float(parts[1]), float(parts[2]))
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        capture.set_variable_vec2('WorldGridExtents', value)
    report['extents'] = [value.x, value.y]
elif verb == 'set3':
    # 运行时给宿主喂一个 vec3 用户参数（eg. ProjectileDirection）
    name = parts[1]
    value = unreal.Vector(float(parts[2]), float(parts[3]), float(parts[4]))
    count = 0
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        capture.set_variable_vec3(name, value)
        count += 1
    report['set3'] = {'name': name, 'value': [value.x, value.y, value.z], 'rigs': count}
elif verb == 'get3':
    name = parts[1]
    values = []
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        try:
            values.append(str(capture.get_variable_vec3(name)))
        except Exception as exc:  # noqa: BLE001
            values.append('ERR:' + str(exc))
    report['get3'] = {'name': name, 'values': values}
elif verb == 'clear':
    world = editor.get_game_world()
    rt = active_rt()
    if world and rt:
        unreal.RenderingLibrary.clear_render_target2d(
            world, rt, unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    report['cleared'] = True
elif verb == 'reinit':
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        capture.reinitialize_system()
        capture.activate(True)
    report['reinitialized'] = True
else:
    time.sleep(2.0)
    report['label'] = parts[1] if len(parts) > 1 else ''
    report['layout'] = layout()

report['rig_count'] = len(rigs())
Path(unreal.Paths.project_saved_dir(), 'BonfireLayout.json').write_text(
    json.dumps(report, indent=2))
unreal.log('BONFIRE_LAYOUT ' + json.dumps(report))
