"""确认并修复：关卡里的 NS_Bonfire_Projectile 是否有 TextureRenderTarget。

    python Scripts/RunEditorPython.py Scripts/FixProjectileRT.py
"""
import json
import time
from pathlib import Path

import unreal

RT_PATH = ('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
           'RenderTargetsNinjaInput/RT_Bonfire')
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {}


def world():
    return editor.get_game_world()


def proj_comp():
    w = world()
    if not w:
        return None
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            for comp in list(actor.get_components_by_class(unreal.NiagaraComponent)) or []:
                a = comp.get_asset()
                if a and a.get_name() == 'NS_Bonfire_Projectile':
                    return comp
        except Exception:  # noqa: BLE001
            continue
    return None


def weigh():
    w = world()
    name = RT_PATH.rsplit('/', 1)[-1]
    rt = unreal.load_asset(RT_PATH + '.' + name)
    if not w or not rt:
        return {'error': 'no rt'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty'}
    total = sx = sy = 0.0
    nonzero = 0
    for index, c in enumerate(pixels):
        v = abs(c.b)
        if v > 1e-4:
            nonzero += 1
        total += v
        sx += v * (index % size)
        sy += v * (index // size)
    out = {'total': round(total, 3), 'coverage': round(nonzero / float(size * size), 4)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
    return out


# 1) 组件上所有跟 texture / variable 有关的方法
comp = proj_comp()
report['component_found'] = comp is not None
if comp:
    methods = sorted(m for m in dir(comp)
                     if 'texture' in m.lower() or 'variable' in m.lower())
    report['methods'] = methods

    # 2) 试设置 TextureRenderTarget
    name = RT_PATH.rsplit('/', 1)[-1]
    rt = unreal.load_asset(RT_PATH + '.' + name)
    report['rt_loaded'] = rt is not None
    attempts = []
    for m in ('set_variable_texture_render_target', 'set_variable_texture'):
        fn = getattr(comp, m, None)
        if not fn:
            attempts.append({'method': m, 'result': 'absent'})
            continue
        try:
            fn('TextureRenderTarget', rt)
            attempts.append({'method': m, 'result': 'ok'})
        except Exception as exc:  # noqa: BLE001
            attempts.append({'method': m, 'result': 'ERR:' + str(exc)})
    report['set_attempts'] = attempts

    # 3) 重新激活让参数生效
    try:
        comp.reinitialize_system()
        comp.activate(True)
        report['reactivated'] = True
    except Exception as exc:  # noqa: BLE001
        report['reactivated'] = 'ERR:' + str(exc)
    time.sleep(20.0)
    report['rt_after_set'] = weigh()

Path(unreal.Paths.project_saved_dir(), 'BonfireFixRT.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_FIXRT ' + json.dumps(report, ensure_ascii=False))
