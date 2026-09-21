"""在编辑器世界里直接跑测试宿主（不依赖 PIE），量它写进 RT 的重心。

    python Scripts/RunEditorPython.py Scripts/BonfireEditorRig.py

动作读 Saved/BonfireEditorRig.txt：
    spawn <x> <y> <z> [system]   生成宿主
    move <dx> <dy> <dz>          平移宿主
    read <label>                 读 RT 重心
    clear                        删掉宿主
"""
import json
from pathlib import Path

import unreal

DEFAULT_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
TAG = 'FluidWriterEditorRig'

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireEditorRig.txt')
action = action_file.read_text().strip() if action_file.exists() else 'read'
parts = action.split()
verb = parts[0] if parts else 'read'

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {'action': action}


def find_rig():
    tag = unreal.Name(TAG)
    for actor in actor_subsystem.get_all_level_actors():
        if actor.actor_has_tag(tag):
            return actor
    return None


def weigh(actor, entry):
    rt = actor.get_active_render_target()
    if not rt:
        entry['error'] = 'no render target'
        return
    entry['rt'] = rt.get_path_name()
    size_x = rt.get_editor_property('size_x')
    size_y = rt.get_editor_property('size_y')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
        editor.get_editor_world(), rt, 0, 0, size_x, size_y)
    if not pixels:
        entry['error'] = 'readback empty'
        return
    for name, weight_of in (('b', lambda c: abs(c.b)), ('a', lambda c: abs(c.a)),
                            ('rgb', lambda c: abs(c.r) + abs(c.g) + abs(c.b))):
        total = 0.0
        sx = 0.0
        sy = 0.0
        peak = 0.0
        for index, color in enumerate(pixels):
            weight = weight_of(color)
            peak = max(peak, weight)
            total += weight
            sx += weight * (index % size_x)
            sy += weight * (index // size_x)
        entry['{}_total'.format(name)] = round(total, 3)
        entry['{}_peak'.format(name)] = round(peak, 5)
        entry['{}_centroid'.format(name)] = (
            [round(sx / total / size_x, 4), round(sy / total / size_y, 4)] if total > 1e-3 else None)


if verb == 'clear':
    actor = find_rig()
    if actor:
        actor_subsystem.destroy_actor(actor)
    report['cleared'] = actor is not None
else:
    if verb == 'spawn':
        old = find_rig()
        if old:
            actor_subsystem.destroy_actor(old)
        location = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
        system_path = parts[4] if len(parts) > 4 else DEFAULT_SYSTEM
        system = unreal.load_asset(system_path)
        report['system'] = system_path
        if not system:
            raise RuntimeError('system not found: ' + system_path)
        actor = actor_subsystem.spawn_actor_from_class(
            unreal.AscendFluidWriterTestActor, location, unreal.Rotator())
        if not actor:
            raise RuntimeError('spawn failed')
        actor.set_actor_label(TAG)
        actor.tags = [unreal.Name(TAG)]
        actor.set_editor_property('system', system)
        actor.apply_parameters()
        # 编辑器视口要实时渲染，Niagara 才会在编辑器世界里推进
        level_editor.editor_set_viewport_realtime(True)
        report['spawned'] = actor.get_name()
    elif verb == 'move':
        actor = find_rig()
        if actor:
            delta = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3]))
            before = actor.get_actor_location()
            actor.set_actor_location(before + delta, False, True)
            report['moved_to'] = [round(v, 1) for v in (before + delta).to_tuple()]

    actor = find_rig()
    if actor:
        capture = actor.get_component_by_class(unreal.NiagaraComponent)
        report['host_location'] = [round(v, 1) for v in actor.get_actor_location().to_tuple()]
        report['asset'] = capture.get_asset().get_name() if capture and capture.get_asset() else None
        report['active'] = capture.is_active() if capture else None
        if capture:
            # 若 bounds 为 0，说明系统根本没在模拟（写不进去只是后果，不是原因）
            try:
                bounds = unreal.SystemLibrary.get_component_bounds(capture)
                report['bounds'] = str(bounds)[:160]
            except Exception as error:
                report['bounds'] = 'ERR {}: {}'.format(type(error).__name__, error)
            for prop in ('desired_age', 'system_age'):
                try:
                    report[prop] = capture.get_editor_property(prop)
                except Exception as error:
                    report[prop] = 'ERR {}'.format(type(error).__name__)
        weigh(actor, report)

Path(unreal.Paths.project_saved_dir(), 'BonfireEditorRig.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_EDITOR_RIG ' + json.dumps(report))
