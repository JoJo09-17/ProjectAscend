"""读 NinjaLive 模拟自己的运行时 RT —— 判断模拟里到底有没有流体。

    python Scripts/RunEditorPython.py Scripts/ProbeSimBuffers.py
"""
import json
from pathlib import Path

import unreal

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {}


def world():
    return editor.get_game_world()


def find_fluid_component():
    w = world()
    if not w:
        return None
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            comps = list(actor.get_components_by_class(unreal.ActorComponent)) or []
        except Exception:  # noqa: BLE001
            continue
        for comp in comps:
            if 'FluidNinja' in comp.get_class().get_name():
                return comp
    return None


def weigh_object(rt):
    w = world()
    if not rt or not w:
        return {'error': 'no rt'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty', 'size': size}
    tot = [0.0] * 4
    nz = [0] * 4
    for c in pixels:
        for i, v in enumerate((c.r, c.g, c.b, c.a)):
            tot[i] += abs(v)
            if abs(v) > 1e-3:
                nz[i] += 1
    n = float(size * size)
    return {
        'size': size,
        'total_rgba': [round(v, 2) for v in tot],
        'mean_rgba': [round(v / n, 4) for v in tot],
        'nonzero_frac': [round(v / n, 4) for v in nz],
    }


comp = find_fluid_component()
report['found'] = comp is not None

if comp:
    try:
        rt_map = comp.get_editor_property('render_targets_map')
    except Exception as exc:  # noqa: BLE001
        rt_map = None
        report['map_error'] = str(exc)
    report['render_targets_map_raw'] = str(rt_map)[:2000] if rt_map else None

    if rt_map:
        # render_targets_map 是 TMap<FString, UTextureRenderTarget2D>
        entries = {}
        try:
            for key, value in rt_map.items():
                entries[str(key)] = value
        except Exception:  # noqa: BLE001
            try:
                for pair in rt_map:
                    entries[str(pair.key)] = pair.value
            except Exception as exc:  # noqa: BLE001
                report['map_iter_error'] = str(exc)
        report['buffer_names'] = sorted(entries.keys())
        report['buffers'] = {}
        for key, rt in entries.items():
            report['buffers'][key] = weigh_object(rt)

    # 外部导出目标
    try:
        ext = comp.get_editor_property('external_render_targets')
        report['external'] = []
        for rt in (ext or []):
            report['external'].append({'name': rt.get_name() if rt else None,
                                       'read': weigh_object(rt)})
    except Exception as exc:  # noqa: BLE001
        report['external_error'] = str(exc)

Path(unreal.Paths.project_saved_dir(), 'BonfireSimBuffers.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_SIMBUF ' + json.dumps(report, ensure_ascii=False))
