"""逐个把 OffsetPosition 挂到各发射器上，用受控对照找出哪个发射器真正影响写入位置。

    python Scripts/SweepOffsetEmitters.py

对每个候选发射器：挂模块 → PIE 读两次（offset=0 与 offset=3000）对比重心。
只有 offset 变化时重心明显移动，才算真正的控制通道。
"""
import json
import os
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
MODULE = '/Niagara/Modules/Update/Position/OffsetPosition'
PARAMETER = 'User.BonfireOffset'
CANDIDATES = ['HiddenParticlesUsedAsNinjaInput', 'VisualizedParticles',
              'NE_ParticleCaptureBasic', 'CompletelyEmpty']

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireSweep.txt')
action = action_file.read_text().strip() if action_file.exists() else 'status'
parts = action.split()
verb = parts[0] if parts else 'status'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
library = unreal.EditorAssetLibrary
api = unreal.AscendEnergyEditorLibrary
report = {'action': action}


def rigs():
    world = editor.get_game_world()
    if not world:
        return []
    return list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))


def centroid():
    """读当前 rig 的 RT，返回 (重心U, 重心V, 覆盖率)。"""
    world = editor.get_game_world()
    if not world or not rigs():
        return None
    actor = rigs()[0]
    rt = actor.get_active_render_target()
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
        return (None, None, 0.0)
    return (round(sx / total / size, 4), round(sy / total / size, 4),
            round(nonzero / float(size * size), 4))


system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

if verb == 'add':
    emitter = parts[1]
    report['emitter'] = emitter
    report['added'] = api.add_update_module_driven_by_user_parameter(
        system, emitter, MODULE, 'Position Offset', 'vec3', PARAMETER)
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)
elif verb == 'begin':
    if not level_editor.is_in_play_in_editor():
        level_editor.editor_request_begin_play()
    report['pie'] = 'starting'
elif verb == 'spawn':
    world = editor.get_game_world()
    unreal.SystemLibrary.execute_console_command(
        world, 'ascend.FluidWriter.Spawn {} 2090 2250 230'.format(SYSTEM))
    report['spawned'] = True
elif verb == 'end':
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    report['pie'] = 'stopping'
elif verb == 'offset':
    value = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
    for actor in rigs():
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        capture.set_variable_vec3('BonfireOffset', value)
    report['offset'] = [value.x, value.y, value.z]
elif verb == 'read':
    u, v, coverage = centroid() or (None, None, None)
    report['label'] = parts[1] if len(parts) > 1 else ''
    report['centroid'] = [u, v]
    report['coverage'] = coverage

Path(unreal.Paths.project_saved_dir(), 'BonfireSweep.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_SWEEP ' + json.dumps(report))
