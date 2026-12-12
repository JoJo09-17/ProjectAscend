"""Run inside a SkyCity PIE session after building the spatial-query fix."""
import json
from pathlib import Path
from statistics import median
from time import perf_counter
import unreal

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert world and 'SkyCity' in world.get_path_name(), 'Start SkyCity PIE first'
env = next(s for s in unreal.ObjectIterator(unreal.AscendEnvironmentSubsystem) if s.get_outer() == world)
foliage = []
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    for component in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
        mesh = component.get_editor_property('static_mesh')
        if mesh and ('/PainterlyGrass/' in mesh.get_path_name() or component.component_has_tag('AscendCombustible')):
            if component.get_instance_count():
                foliage.append(component)
assert foliage, 'No combustible foliage loaded'
# Procedural islands can finish building after the subsystem's initial discovery.
env.refresh_foliage()
contact = foliage[0].get_instance_transform(0, world_space=True).translation
heat_before = env.get_burn_state(contact).heat
env.apply_element(contact, 1, unreal.AscendElement.FIRE, 1.e-5)
assert env.get_burn_state(contact).heat > heat_before, 'Known grass root was not registered by the spatial query'
report = {'world': world.get_path_name(), 'foliage_instances': sum(c.get_instance_count() for c in foliage), 'samples': []}
locations = [('empty', unreal.Vector(0, 0, 10000000))]
for i, component in enumerate(foliage):
    locations.append(('grass_' + str(i), component.get_instance_transform(component.get_instance_count() // 2, world_space=True).translation))
for label, point in locations:
    start_pose = unreal.Transform(location=point)
    end_pose = unreal.Transform(location=point + unreal.Vector(100, 0, 0), rotation=unreal.Rotator(0, 60, 0))
    for element in [unreal.AscendElement.NONE, unreal.AscendElement.FIRE, unreal.AscendElement.WATER]:
        elapsed = []
        for _ in range(21):
            start = perf_counter()
            # Negligible exposure exercises the complete query without igniting the benchmark area.
            env.apply_element_box_sweep(start_pose, end_pose, unreal.Vector(100, 5, 5), element, 1.e-9)
            elapsed.append((perf_counter() - start) * 1000)
        report['samples'].append({'location': label, 'element': str(element), 'median_ms': median(elapsed[1:]), 'max_ms': max(elapsed[1:])})
output = Path(unreal.Paths.project_saved_dir()) / 'Profiling' / 'FireTrace' / 'spatial_query_after.json'
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(report, indent=2), encoding='utf-8')
print('ELEMENT_SWEEP_BENCHMARK', json.dumps(report))
