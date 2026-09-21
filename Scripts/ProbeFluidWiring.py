"""查 FluidNinja 组件在场景里的接线：输入材质 / 输出材质 / TraceMesh。

    python Scripts/RunEditorPython.py Scripts/ProbeFluidWiring.py

动作读 Saved/BonfireWiring.txt：find | readrt
"""
import json
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireWiring.txt')
action = action_file.read_text().strip() if action_file.exists() else 'find'
verb = action.split()[0] if action.split() else 'find'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {'action': action}

PROPS = [
    'InputMaterials', 'UseRenderTargetAsInput', 'InputSceneCaptureCamera',
    'OutputMaterials', 'SecondaryOutputMaterials', 'TertiaryOutputMaterials',
    'OutputMaterialSelected', 'TraceMeshInvisible', 'SimulationMode',
    'EnablePainterDoubleBuffering', 'UsePAINTER_V2_ToTrackObjects',
    'DisableComponent', 'ResolutionX', 'ResolutionY',
]


def world():
    return editor.get_game_world()


def dump_component(comp):
    out = {'class': comp.get_class().get_name(), 'name': comp.get_name(),
           'owner': comp.get_outer().get_name() if comp.get_outer() else None}
    for prop in PROPS:
        try:
            value = comp.get_editor_property(prop)
            if isinstance(value, (list, tuple)):
                out[prop] = [str(v) for v in value]
            elif value is None:
                out[prop] = None
            else:
                out[prop] = str(value)
        except Exception as exc:  # noqa: BLE001
            out[prop] = 'ERR'
    try:
        out['world_location'] = [round(v, 1) for v in comp.get_world_location().to_tuple()]
    except Exception:  # noqa: BLE001
        pass
    return out


def rt_contents(path):
    w = world()
    name = path.rsplit('/', 1)[-1]
    rt = unreal.load_asset(path + '.' + name)
    if not rt or not w:
        return {'error': 'missing', 'path': path}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'empty', 'path': path}
    # 全通道统计
    tot = [0.0] * 4
    nonzero = 0
    for c in pixels:
        for i, v in enumerate((c.r, c.g, c.b, c.a)):
            tot[i] += abs(v)
            if abs(v) > 1e-4:
                nonzero += 1
    return {'path': path, 'size': size,
            'channel_totals': [round(v, 2) for v in tot],
            'coverage': round(nonzero / float(size * size * 4), 4)}


w = world()
report['in_pie'] = w is not None
if w:
    components = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            comps = list(actor.get_components_by_class(unreal.ActorComponent)) or []
        except Exception:  # noqa: BLE001
            continue
        for comp in comps:
            cname = comp.get_class().get_name()
            if 'FluidNinja' in cname or 'NinjaLive' in cname:
                components.append(dump_component(comp))
    report['fluid_components'] = components
    report['fluid_component_count'] = len(components)

    # 场景里所有 Niagara 组件
    niagaras = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            for comp in list(actor.get_components_by_class(unreal.NiagaraComponent)) or []:
                a = comp.get_asset()
                niagaras.append({'actor': actor.get_name(),
                                 'asset': a.get_name() if a else None,
                                 'active': comp.is_active()})
        except Exception:  # noqa: BLE001
            continue
    report['niagaras'] = niagaras

if verb == 'readrt':
    report['rts'] = [
        rt_contents('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RenderTargetsNinjaInput/RT_Bonfire'),
        rt_contents('/Game/FluidNinjaLive/UseCases/TempRenderTargets/RT_FluidTemp1_clamped'),
        rt_contents('/Game/FluidNinjaLive/UseCases/TempRenderTargets/RT_FluidTemp2_clamped'),
        rt_contents('/Game/FluidNinjaLive/UseCases/TempRenderTargets/RT_FluidTemp3_clamped'),
        rt_contents('/Game/FluidNinjaLive/UseCases/TempRenderTargets/RT_FluidTemp4_clamped'),
    ]

Path(unreal.Paths.project_saved_dir(), 'BonfireWiring.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_WIRING ' + json.dumps(report, ensure_ascii=False))
