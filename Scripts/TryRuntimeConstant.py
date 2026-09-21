"""决定性实验：能否在运行时用 Constants.* 名字覆盖 rapid iteration 参数。

若能，就不需要手工建"参数 -> 模块输入"链接了。

    python Scripts/RunEditorPython.py Scripts/TryRuntimeConstant.py

动作读 Saved/BonfireConst.txt：
    read                          打印当前参数 + RT 布局
    set <name> <x> <y> <z>        给角色组件设 vec3
    get <name>                    读回
"""
import json
import time
from pathlib import Path

import unreal

CONST_POS = ('Constants.HiddenParticlesUsedAsNinjaInput.'
             'InitializeParticle.Position Offset')
RT_PATH = ('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
           'RenderTargetsNinjaInput/RT_Bonfire')

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireConst.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {'action': action, 'const_name': CONST_POS}


def world():
    return editor.get_game_world()


def character_component():
    """角色身上跑 NS_Bonfire1 的那个 Niagara 组件。"""
    w = world()
    if not w:
        return None
    pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
    if not pawn:
        return None
    for comp in pawn.get_components_by_class(unreal.NiagaraComponent) or []:
        asset = comp.get_asset()
        if asset and asset.get_name() == 'NS_Bonfire1':
            return comp
    return None


def rt_layout():
    w = world()
    name = RT_PATH.rsplit('/', 1)[-1]
    rt = unreal.load_asset(RT_PATH + '.' + name)
    if not rt or not w:
        return {'error': 'rt missing'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty'}
    GRID = 8
    total = sx = sy = 0.0
    nonzero = 0
    cells = [[0.0] * GRID for _ in range(GRID)]
    for index, color in enumerate(pixels):
        weight = abs(color.b)
        x = index % size
        y = index // size
        if weight > 1e-4:
            nonzero += 1
        total += weight
        sx += weight * x
        sy += weight * y
        cells[min(GRID - 1, y * GRID // size)][min(GRID - 1, x * GRID // size)] += weight
    out = {'total': round(total, 3), 'coverage': round(nonzero / float(size * size), 4)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
        out['hot'] = sorted(
            [{'r': r, 'c': c, 'pct': round(100.0 * cells[r][c] / total, 1)}
             for r in range(GRID) for c in range(GRID) if cells[r][c] > 0.02 * total],
            key=lambda e: -e['pct'])[:5]
    return out


def component_params(comp):
    info = {}
    for name, getter in (('WorldGridExtents', 'get_variable_vec2'),
                         ('ProjectileDirection', 'get_variable_vec3')):
        try:
            info[name] = str(getattr(comp, getter)(name))
        except Exception as exc:  # noqa: BLE001
            info[name] = 'ERR:' + str(exc)
    return info


if verb == 'read':
    comp = character_component()
    report['found'] = comp is not None
    if comp:
        report['params'] = component_params(comp)
        try:
            report['const_current'] = str(
                comp.get_variable_vec3(CONST_POS))
        except Exception as exc:  # noqa: BLE001
            report['const_current'] = 'ERR:' + str(exc)
    report['rt'] = rt_layout()
elif verb == 'set':
    # 名字里可能有空格，所以取最后 3 个 token 当 xyz，其余全部当名字
    value = unreal.Vector(float(parts[-3]), float(parts[-2]), float(parts[-1]))
    name = ' '.join(parts[1:-3]) if len(parts) > 4 else CONST_POS
    comp = character_component()
    report['found'] = comp is not None
    if comp:
        comp.set_variable_vec3(name, value)
        report['set'] = {'name': name, 'value': [value.x, value.y, value.z]}
        try:
            report['readback'] = str(comp.get_variable_vec3(name))
        except Exception as exc:  # noqa: BLE001
            report['readback'] = 'ERR:' + str(exc)
elif verb == 'get':
    comp = character_component()
    if comp:
        try:
            report['value'] = str(comp.get_variable_vec3(parts[1]))
        except Exception as exc:  # noqa: BLE001
            report['value'] = 'ERR:' + str(exc)
else:
    time.sleep(2.0)
    report['rt'] = rt_layout()

Path(unreal.Paths.project_saved_dir(), 'BonfireConst.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_CONST ' + json.dumps(report, ensure_ascii=False))
