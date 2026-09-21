"""严格验证：NS_Bonfire_Projectile 写进真实 RT_Bonfire 的位置随 ProjectilePosition 变化。

关键：Niagara 采集系统不是自包含的 —— 需要宿主喂 12 个用户参数，否则静默不写。
所以用 AAscendFluidWriterTestActor 当宿主，但把它的 RT 指向真正的 RT_Bonfire。
同时停掉关卡里其它往 RT_Bonfire 写的系统（角色 NS_Bonfire1、道具 NS_Bonfire）。

    python Scripts/RunEditorPython.py Scripts/VerifyRTBonfireWrite.py

动作读 Saved/BonfireVerify.txt：
    begin | end
    rig                 spawn 宿主 + 指向 RT_Bonfire + 静音其它写入者
    clear               清空 RT_Bonfire
    pp <x> <y> <z>      给宿主喂 ProjectilePosition
    read <label>        读 RT_Bonfire 的 B 通道重心
"""
import json
import time
from pathlib import Path

import unreal

RT_PATH = ('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
           'RenderTargetsNinjaInput/RT_Bonfire')
THIS_SYSTEM = '/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile'
WRITERS = ('NS_Bonfire', 'NS_Bonfire1', 'NS_Bonfire_Projectile')

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireVerify.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def world():
    return editor.get_game_world()


def load_rt():
    return unreal.load_asset(RT_PATH + '.' + RT_PATH.rsplit('/', 1)[-1])


def rigs():
    w = world()
    if not w:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(
        w, unreal.AscendFluidWriterTestActor))


def rig_component():
    for actor in rigs():
        comp = actor.get_component_by_class(unreal.NiagaraComponent)
        if comp:
            return actor, comp
    return None, None


def silence_other_writers(keep):
    stopped = []
    w = world()
    if not w:
        return stopped
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            comps = list(actor.get_components_by_class(unreal.NiagaraComponent)) or []
        except Exception:  # noqa: BLE001
            continue
        for comp in comps:
            if comp == keep:
                continue
            a = comp.get_asset()
            n = a.get_name() if a else ''
            if n in WRITERS:
                try:
                    comp.deactivate()
                    stopped.append('{}@{}'.format(n, actor.get_name()))
                except Exception as exc:  # noqa: BLE001
                    stopped.append('FAIL {}:{}'.format(n, exc))
    return stopped


def weigh(label=''):
    w = world()
    rt = load_rt()
    if not w or not rt:
        return {'error': 'no world/rt'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty'}
    GRID = 8
    total = sx = sy = 0.0
    nonzero = 0
    cells = [[0.0] * GRID for _ in range(GRID)]
    for index, color in enumerate(pixels):
        v = abs(color.b)
        x = index % size
        y = index // size
        if v > 1e-4:
            nonzero += 1
        total += v
        sx += v * x
        sy += v * y
        cells[min(GRID - 1, y * GRID // size)][min(GRID - 1, x * GRID // size)] += v
    out = {'label': label, 'rt': 'RT_Bonfire', 'size': size,
           'total': round(total, 3), 'coverage': round(nonzero / float(size * size), 4)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
        out['hot'] = sorted(
            [{'r': r, 'c': c, 'pct': round(100.0 * cells[r][c] / total, 1)}
             for r in range(GRID) for c in range(GRID) if cells[r][c] > 0.02 * total],
            key=lambda e: -e['pct'])[:5]
    return out


if verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
elif verb == 'rig':
    report['stopped_before'] = silence_other_writers(None)
    w = world()
    unreal.SystemLibrary.execute_console_command(
        w, 'ascend.FluidWriter.Spawn {} 0 0 120'.format(THIS_SYSTEM))
    time.sleep(3.0)
    actor, comp = rig_component()
    report['rig'] = actor.get_name() if actor else None
    if comp:
        comp.set_variable_texture_render_target('TextureRenderTarget', load_rt())
        comp.set_variable_vec2('WorldGridExtents', unreal.Vector2D(1000.0, 1000.0))
        comp.reinitialize_system()
        comp.activate(True)
        report['rt_repointed'] = 'RT_Bonfire'
    report['stopped_after'] = silence_other_writers(comp)
    time.sleep(22.0)
    report['read'] = weigh('after_rig')
elif verb == 'clear':
    w = world()
    rt = load_rt()
    if w and rt:
        unreal.RenderingLibrary.clear_render_target2d(w, rt, unreal.LinearColor(0, 0, 0, 0))
        report['cleared'] = True
elif verb == 'pp':
    value = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
    _, comp = rig_component()
    if comp:
        comp.set_variable_vec3('ProjectilePosition', value)
        report['set'] = [value.x, value.y, value.z]
    else:
        report['error'] = 'no rig'
elif verb == 'read':
    time.sleep(1.0)
    report['read'] = weigh(parts[1] if len(parts) > 1 else '')

Path(unreal.Paths.project_saved_dir(), 'BonfireVerify.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_VERIFY ' + json.dumps(report, ensure_ascii=False))
