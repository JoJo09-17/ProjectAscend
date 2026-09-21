"""给关卡里的 NS_Bonfire_Projectile 补齐 12 个宿主参数，让它能写进 RT_Bonfire。

    python Scripts/RunEditorPython.py Scripts/FeedProjectileActor.py

参数值取自 AAscendFluidWriterTestActor 的默认值（那套值是已知能写入的）。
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


def load_rt():
    return unreal.load_asset(RT_PATH + '.' + RT_PATH.rsplit('/', 1)[-1])


def find_components():
    """所有 NS_Bonfire* Niagara 组件。"""
    out = []
    w = world()
    if not w:
        return out
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            for comp in list(actor.get_components_by_class(unreal.NiagaraComponent)) or []:
                a = comp.get_asset()
                n = a.get_name() if a else ''
                if n in ('NS_Bonfire', 'NS_Bonfire1', 'NS_Bonfire_Projectile'):
                    out.append((n, actor.get_name(), comp))
        except Exception:  # noqa: BLE001
            continue
    return out


def weigh(label=''):
    w = world()
    rt = load_rt()
    if not w or not rt:
        return {'error': 'no rt'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty'}
    GRID = 8
    total = sx = sy = 0.0
    nonzero = 0
    cells = [[0.0] * GRID for _ in range(GRID)]
    for index, c in enumerate(pixels):
        v = abs(c.b)
        x = index % size
        y = index // size
        if v > 1e-4:
            nonzero += 1
        total += v
        sx += v * x
        sy += v * y
        cells[min(GRID - 1, y * GRID // size)][min(GRID - 1, x * GRID // size)] += v
    out = {'label': label, 'total': round(total, 3),
           'coverage': round(nonzero / float(size * size), 4)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
        out['hot'] = sorted(
            [{'r': r, 'c': c, 'pct': round(100.0 * cells[r][c] / total, 1)}
             for r in range(GRID) for c in range(GRID) if cells[r][c] > 0.02 * total],
            key=lambda e: -e['pct'])[:5]
    return out


def feed(comp):
    """补齐 AAscendFluidWriterTestActor::ApplyParameters 里那 12 个参数。"""
    done = []
    rt = load_rt()
    calls = [
        ('TextureRenderTarget', 'set_variable_texture_render_target', rt),
        ('WorldGridExtents', 'set_variable_vec2', unreal.Vector2D(1000.0, 1000.0)),
        ('NumCellsX', 'set_variable_int', 256),
        ('NumCellsY', 'set_variable_int', 256),
        ('ResolutionMult', 'set_variable_float', 1.0),
        ('ParticleScale', 'set_variable_float', 10.0),
        ('GradientScale', 'set_variable_float', 1.0),
        ('AutoSpriteSize', 'set_variable_bool', True),
        ('DepthScale', 'set_variable_float', 300.0),
        ('VelocityScale', 'set_variable_float', 0.01),
        ('ClampVelocity', 'set_variable_bool', True),
    ]
    for name, method, value in calls:
        try:
            getattr(comp, method)(name, value)
            done.append(name)
        except Exception as exc:  # noqa: BLE001
            done.append('FAIL {}:{}'.format(name, exc))
    return done


comps = find_components()
report['components'] = [{'asset': n, 'actor': a} for n, a, _ in comps]

target = None
for n, a, c in comps:
    if n == 'NS_Bonfire_Projectile' and 'NiagaraActor' in a:
        target = (n, a, c)
        break
if target is None:
    for n, a, c in comps:
        if n == 'NS_Bonfire_Projectile':
            target = (n, a, c)
            break

if target:
    asset, actor_name, comp = target
    report['target'] = {'asset': asset, 'actor': actor_name}
    # 先停掉其它写入者 + 宿主 rig
    silenced = []
    for n, a, c in comps:
        if c is comp:
            continue
        try:
            c.deactivate()
            silenced.append('{}@{}'.format(n, a))
        except Exception:  # noqa: BLE001
            pass
    # 宿主 rig 也停掉
    w = world()
    for ra in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AscendFluidWriterTestActor):
        rc = ra.get_component_by_class(unreal.NiagaraComponent)
        if rc:
            rc.deactivate()
            silenced.append('RIG@' + ra.get_name())
    report['silenced'] = silenced

    report['fed'] = feed(comp)
    comp.reinitialize_system()
    comp.activate(True)

    # 清 RT 后等它写
    rt = load_rt()
    unreal.RenderingLibrary.clear_render_target2d(w, rt, unreal.LinearColor(0, 0, 0, 0))
    time.sleep(25.0)
    report['rt_after_feed'] = weigh('after_feed')
else:
    report['error'] = 'no NS_Bonfire_Projectile component found'

Path(unreal.Paths.project_saved_dir(), 'BonfireFeed.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_FEED ' + json.dumps(report, ensure_ascii=False))
