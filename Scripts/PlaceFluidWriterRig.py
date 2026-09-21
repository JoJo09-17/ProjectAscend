"""在位放置/移除测试宿主，并保存关卡，使其在 PIE 里存在。

    python Scripts/RunEditorPython.py Scripts/PlaceFluidWriterRig.py

动作读 Saved/BonfirePlace.txt：place [x y z] [system] | remove | list
"""
from pathlib import Path

import unreal

DEFAULT_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
TAG = 'FluidWriterRig'

action = Path(unreal.Paths.project_saved_dir(), 'BonfirePlace.txt').read_text().strip()
parts = action.split()
verb = parts[0] if parts else 'list'

actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def find_all():
    tag = unreal.Name(TAG)
    return [actor for actor in actor_subsystem.get_all_level_actors() if actor.actor_has_tag(tag)]


report = {'action': action, 'placed': len(find_all())}

if verb == 'place':
    for actor in find_all():
        actor_subsystem.destroy_actor(actor)
    location = unreal.Vector(float(parts[1]), float(parts[2]), float(parts[3])) \
        if len(parts) >= 4 else unreal.Vector(2090.0, 2250.0, 230.0)
    system_path = parts[4] if len(parts) > 4 else DEFAULT_SYSTEM
    system = unreal.load_asset(system_path)
    if not system:
        raise RuntimeError('system not found: ' + system_path)
    actor = actor_subsystem.spawn_actor_from_class(
        unreal.AscendFluidWriterTestActor, location, unreal.Rotator())
    if not actor:
        raise RuntimeError('spawn failed')
    actor.set_actor_label(TAG)
    actor.tags = [unreal.Name(TAG)]
    actor.set_editor_property('system', system)
    # 生成参数也一并写进关卡，PIE 复制时才会带上
    actor.apply_parameters()
    report['location'] = [round(v, 1) for v in location.to_tuple()]
    report['system'] = system_path
elif verb == 'remove':
    for actor in find_all():
        actor_subsystem.destroy_actor(actor)
    report['placed'] = 0

if verb in ('place', 'remove'):
    report['saved_map'] = level_editor.save_current_level()

report['placed_after'] = len(find_all())
for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_PLACE DONE')
