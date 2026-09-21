"""PIE GPU readback. Actions are in Saved/ProjectileCanvas/action.txt; never sleep on the game thread."""
import json
from pathlib import Path
import unreal

out = Path(unreal.Paths.project_saved_dir()) / 'ProjectileCanvas'
parts = (out / 'action.txt').read_text().split()
action = parts[0]
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert world
pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
canvas = pawn.get_component_by_class(unreal.FluidNinjaCppComponent)
mesh = canvas.get_editor_property('TraceMeshComponent')
rt = canvas.get_editor_property('InputRenderTarget')
report = {'action': action}
orbs = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnergyOrb))

if action == 'isolate':
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for fx in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = fx.get_asset()
            if asset and 'Bonfire' in asset.get_name() and not isinstance(actor, unreal.AscendEnergyOrb):
                fx.deactivate()
    unreal.SystemLibrary.execute_console_command(world, 'ascend.Energy.SpawnOrb 1 0')
    # Export the actual trace mesh UVs to check handedness rather than assume it.
    task = unreal.AssetExportTask()
    task.object = mesh.get_editor_property('static_mesh')
    task.filename = str(out / 'trace_mesh.obj')
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    task.exporter = unreal.StaticMeshExporterOBJ()
    report['exported_mesh'] = unreal.Exporter.run_asset_export_task(task)
elif action == 'move':
    assert orbs
    transform = mesh.get_world_transform()
    local = unreal.Vector(*[float(v) for v in parts[1:4]])
    location = unreal.MathLibrary.transform_location(transform, local)
    index = int(parts[4]) if len(parts) > 4 else 0
    orbs[index].set_actor_location(location, False, False)
    report['location'] = list(location.to_tuple())
elif action == 'player':
    delta = unreal.Vector(*[float(v) for v in parts[1:4]])
    pawn.set_actor_location(pawn.get_actor_location() + delta, False, False)
elif action == 'camera':
    boom = pawn.get_component_by_class(unreal.SpringArmComponent)
    boom.set_world_rotation(unreal.Rotator(pitch=float(parts[1]), yaw=float(parts[2]), roll=0), False, False)
elif action == 'spawn':
    unreal.SystemLibrary.execute_console_command(world, 'ascend.Energy.SpawnOrb 1 0')
elif action == 'consume':
    for orb in orbs:
        orb.finish_absorb()
elif action == 'screenshot':
    canvas.set_component_tick_enabled(True)
    for orb in orbs:
        unreal.SystemLibrary.draw_debug_sphere(world, orb.get_actor_location(), 18, 16,
                                               unreal.LinearColor(0, 1, 1, 1), 10, 1)
    unreal.SystemLibrary.execute_console_command(world, 'HighResShot 1')
elif action == 'freeze':
    canvas.set_component_tick_enabled(False)
    unreal.RenderingLibrary.clear_render_target2d(world, rt, unreal.LinearColor(0, 0, 0, 0))
elif action == 'clear':
    unreal.RenderingLibrary.clear_render_target2d(world, rt, unreal.LinearColor(0, 0, 0, 0))
elif action == 'resume':
    canvas.set_component_tick_enabled(True)
elif action == 'particles':
    fx = orbs[0].get_component_by_class(unreal.NiagaraComponent)
    cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(fx)
    report['captured'] = unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(
        cache, unreal.NiagaraSimCacheCreateParameters(), fx)
    report['emitters'] = {}
    for name in cache.get_emitter_names():
        positions = cache.read_position_attribute('Position', name)
        raw = cache.read_position_attribute('Position', name, False)
        report['emitters'][str(name)] = {'count': len(positions), 'positions': [list(p.to_tuple()) for p in positions[:5]],
                                       'raw': [list(p.to_tuple()) for p in raw[:5]]}
    report['params'] = {key: str(fx.get_variable_float(key)) for key in ('ResolutionMult', 'ParticleScale', 'GradientScale', 'DepthScale')}
    report['normal'] = str(fx.get_variable_vec3('NinjaCanvasNormal'))
    report['origin'] = str(fx.get_variable_vec3('NinjaCanvasOrigin'))
elif action == 'read':
    width = rt.get_editor_property('size_x')
    height = rt.get_editor_property('size_y')
    pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(world, rt, 0, 0, width, height, normalize=False)
    total = sum(max(0, c.b) for c in pixels)
    report['mass'] = total
    report['rt'] = rt.get_path_name()
    report['channel_mass'] = [sum(abs(getattr(c, channel)) for c in pixels) for channel in ('r', 'g', 'b', 'a')]
    report['pixel_count'] = len(pixels)
    remaining = {i for i, c in enumerate(pixels) if c.b > 0.001}
    report['regions'] = []
    while remaining:
        stack = [remaining.pop()]
        indices = []
        while stack:
            i = stack.pop()
            indices.append(i)
            for neighbor in (i-1, i+1, i-width, i+width):
                if neighbor in remaining and abs(neighbor % width - i % width) <= 1:
                    remaining.remove(neighbor)
                    stack.append(neighbor)
        mass = sum(pixels[i].b for i in indices)
        report['regions'].append({'mass': mass, 'uv': [sum(pixels[i].b * (i % width + .5) for i in indices)/mass/width,
                                                      sum(pixels[i].b * (i // width + .5) for i in indices)/mass/height]})
    report['centroid'] = [sum(max(0, c.b) * (i % width + .5) for i, c in enumerate(pixels)) / total / width,
                          sum(max(0, c.b) * (i // width + .5) for i, c in enumerate(pixels)) / total / height] if total else None
    report['orbs'] = []
    cam = unreal.GameplayStatics.get_player_camera_manager(world, 0).get_camera_location()
    transform = mesh.get_world_transform()
    origin = mesh.get_world_location()
    normal = unreal.MathLibrary.transform_direction(transform, unreal.Vector(0, 0, 1))
    for orb in orbs:
        fx = orb.get_component_by_class(unreal.NiagaraComponent)
        pos = orb.get_actor_location()
        ray = pos - cam
        denom = ray.dot(normal)
        hit = cam + ray * ((origin-cam).dot(normal) / denom) if abs(denom) > 1e-6 else pos
        local = unreal.MathLibrary.inverse_transform_location(transform, hit)
        report['orbs'].append({'name': orb.get_name(), 'system': fx.get_asset().get_name(),
                               'active': fx.is_active(), 'enabled': fx.get_variable_float('NinjaCanvasEnabled')[0],
                               'expected_local': list(local.to_tuple()), 'location': list(pos.to_tuple()),
                               'canvas_matrix': str(fx.get_variable_matrix('NinjaWorldToCanvas'))})
    label = parts[1] if len(parts) > 1 else 'read'
    (out / (label + '.json')).write_text(json.dumps(report, indent=2, default=str))
(out / 'latest.json').write_text(json.dumps(report, indent=2, default=str))
unreal.log('PROJECTILE_CANVAS_VERIFY ' + json.dumps(report, default=str))
