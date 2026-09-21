"""在有角色（Manny）的环境里找 NS_Bonfire1 的运行时实例。

    python Scripts/RunEditorPython.py Scripts/ProbeCharacterFluid.py

动作读 Saved/BonfireChar.txt：
    begin | end | find | layout <label>
"""
import json
import time
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireChar.txt')
action = action_file.read_text().strip() if action_file.exists() else 'find'
parts = action.split()
verb = parts[0] if parts else 'find'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}

BONFIRE = ('NS_Bonfire', 'NS_Bonfire1')


def world():
    return editor.get_game_world()


def all_niagara_components():
    """(actor, component) 对，覆盖世界里所有 Niagara 组件。"""
    out = []
    w = world()
    if not w:
        return out
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        try:
            comps = actor.get_components_by_class(unreal.NiagaraComponent)
        except Exception:  # noqa: BLE001
            continue
        for comp in comps or []:
            out.append((actor, comp))
    return out


def scene_summary():
    w = world()
    info = {'in_pie': w is not None}
    if not w:
        return info
    pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
    info['player_pawn'] = pawn.get_name() if pawn else None
    info['player_class'] = pawn.get_class().get_name() if pawn else None
    if pawn:
        info['pawn_location'] = [round(v, 1) for v in pawn.get_actor_location().to_tuple()]
        mesh = pawn.get_component_by_class(unreal.SkeletalMeshComponent)
        info['pawn_mesh'] = mesh.get_name() if mesh else None
        if mesh:
            info['pawn_mesh_asset'] = (
                mesh.get_editor_property('skeletal_mesh').get_name()
                if mesh.get_editor_property('skeletal_mesh') else None)
    comps = []
    for actor, comp in all_niagara_components():
        asset = comp.get_asset()
        comps.append({
            'actor': actor.get_name(),
            'actor_class': actor.get_class().get_name(),
            'component': comp.get_name(),
            'asset': asset.get_name() if asset else None,
            'active': comp.is_active(),
            'world_location': [round(v, 1) for v in comp.get_world_location().to_tuple()],
        })
    info['niagara_components'] = comps
    info['niagara_count'] = len(comps)
    return info


def weigh(comp, size=256):
    w = world()
    rt = None
    try:
        rt = comp.get_variable_texture_render_target('TextureRenderTarget')
    except Exception:  # noqa: BLE001
        pass
    if not rt:
        return {'error': 'no TextureRenderTarget on component'}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty', 'rt': rt.get_name()}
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
    out = {'rt': rt.get_name(), 'rt_size': size, 'total': round(total, 3),
           'coverage': round(nonzero / float(size * size), 4), 'peak': round(peak, 5)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
    return out


def read_rt_asset(path, label=''):
    """直接读一个 RT 资产，输出 8x8 质量分布（看是不是身体形状）。"""
    w = world()
    name = path.rsplit('/', 1)[-1]
    rt = (unreal.EditorAssetLibrary.load_asset(path)
          or unreal.EditorAssetLibrary.load_asset(path + '.' + name)
          or unreal.load_asset(path + '.' + name))
    if not rt:
        return {'error': 'rt asset missing', 'path': path}
    size = rt.get_editor_property('size_x')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(w, rt, 0, 0, size, size)
    if not pixels:
        return {'error': 'readback empty', 'path': path, 'rt': rt.get_name()}
    GRID = 8
    total = sx = sy = peak = 0.0
    nonzero = 0
    cells = [[0.0] * GRID for _ in range(GRID)]
    for index, color in enumerate(pixels):
        weight = abs(color.b)
        x = index % size
        y = index // size
        if weight > 1e-4:
            nonzero += 1
        peak = max(peak, weight)
        total += weight
        sx += weight * x
        sy += weight * y
        cells[min(GRID - 1, y * GRID // size)][min(GRID - 1, x * GRID // size)] += weight
    out = {'path': path, 'label': label, 'rt': rt.get_name(), 'rt_size': size,
           'total': round(total, 3), 'coverage': round(nonzero / float(size * size), 4),
           'peak': round(peak, 5)}
    if total > 1e-3:
        out['centroid'] = [round(sx / total / size, 4), round(sy / total / size, 4)]
        out['mass_pct'] = [[round(100.0 * v / total, 1) for v in row] for row in cells]
        rows = [r for r in range(GRID) if sum(cells[r]) > 0]
        cols = [c for c in range(GRID) if sum(cells[r][c] for r in range(GRID)) > 0]
        out['occupied_rows'] = rows
        out['occupied_cols'] = cols
        out['extent_cells'] = [len(rows), len(cols)]
    return out


if verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
elif verb == 'readrt':
    report['rt_readings'] = [
        read_rt_asset('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RenderTargetsNinjaInput/RT_Bonfire',
                      'RT_Bonfire'),
        read_rt_asset('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RenderTargetsNinjaInput/RT_BonfireSmoke',
                      'RT_BonfireSmoke'),
    ]
elif verb == 'layout':
    report['label'] = parts[1] if len(parts) > 1 else ''
    report['scene'] = scene_summary()
    readings = []
    for actor, comp in all_niagara_components():
        asset = comp.get_asset()
        name = asset.get_name() if asset else ''
        if any(name.startswith(b) for b in BONFIRE):
            readings.append({'actor': actor.get_name(), 'asset': name,
                             'read': weigh(comp)})
    report['readings'] = readings
else:
    time.sleep(3.0)
    report['scene'] = scene_summary()

Path(unreal.Paths.project_saved_dir(), 'BonfireChar.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_CHAR ' + json.dumps(report, ensure_ascii=False))
