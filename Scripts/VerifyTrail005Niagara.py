import json
import time
import traceback
from pathlib import Path
import unreal

root = '/Game/TrailMaster/Particle/Trail/Trail_001-010/Trail_005'
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
report = {'status': 'running', 'assets': []}
components = []
for name in ('P_Particle_005', 'P_Trail_005'):
    system = unreal.load_asset(root + '/' + name + '_Converted')
    assert isinstance(system, unreal.NiagaraSystem)
    source = unreal.load_asset(root + '/' + name)
    fx = unreal.FXConverterUtilitiesLibrary
    names = [str(fx.get_cascade_emitter_name(e)) for e in fx.get_cascade_system_emitters(source)]
    count = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
    assert count == len(names), (count, names)
    component = unreal.NiagaraFunctionLibrary.spawn_system_at_location(world, system, unreal.Vector(0, 0, 300), auto_destroy=False, auto_activate=False)
    assert component
    components.append((component, names))
    report['assets'].append({'path': system.get_path_name(), 'emitters': names, 'emitter_count': count})

started = time.monotonic()
def verify(dt):
    if time.monotonic() - started < 5:
        return
    unreal.unregister_slate_post_tick_callback(handle)
    try:
        for (component, names), row in zip(components, report['assets']):
            component.set_force_solo(True)
            component.activate(True)
            row['particle_counts'] = {}
            for step in range(60):
                component.set_world_location(unreal.Vector(step * 5, 0, 300), False, False)
                component.advance_simulation(1, 1/60)
                if step % 5 == 0 or step == 59:
                    cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(component)
                    result = unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(cache, unreal.NiagaraSimCacheCreateParameters(), component)
                    cache = result[1] if isinstance(result, tuple) else result
                    assert cache and cache.get_num_frames() > 0, row
                    names = [str(cache.get_emitter_name(i)) for i in range(cache.get_num_emitters())]
                    for name in names:
                        row['particle_counts'][name] = max(row['particle_counts'].get(name, 0), len(cache.read_position_attribute('Position', name)))
            assert all(row['particle_counts'].values()), row
            assert unreal.EditorAssetLibrary.save_loaded_asset(component.get_asset(), False)
        report['status'] = 'passed'
    except Exception:
        report['status'] = 'failed'
        report['error'] = traceback.format_exc()
    finally:
        for component, _ in components:
            component.destroy_component(component)
        Path(unreal.Paths.project_saved_dir(), 'Trail005Verification.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print('TRAIL_VERIFY', json.dumps(report))

handle = unreal.register_slate_post_tick_callback(verify)
