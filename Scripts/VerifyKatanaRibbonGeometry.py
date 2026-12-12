import json
import time
import traceback
from pathlib import Path
import unreal

system = unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_Trail')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
component = unreal.NiagaraFunctionLibrary.spawn_system_at_location(world, system, unreal.Vector(0, 0, 300), auto_destroy=False, auto_activate=False)
assert component
started = time.monotonic()
def verify(dt):
    if time.monotonic() - started < 3:
        return
    unreal.unregister_slate_post_tick_callback(handle)
    report = {}
    try:
        rotation = unreal.Rotator(pitch=23, yaw=37, roll=0)
        axis = unreal.MathLibrary.get_forward_vector(rotation)
        component.set_force_solo(True)
        component.activate(True)
        for i in range(12):
            component.set_world_location_and_rotation(unreal.Vector(i*5, 0, 300), rotation, False, False)
            component.advance_simulation(1, 1/60)
        cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(component)
        result = unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(cache, unreal.NiagaraSimCacheCreateParameters(), component)
        cache = result[1] if isinstance(result, tuple) else result
        assert cache and cache.get_num_frames()
        name = cache.get_emitter_name(0)
        facing = list(cache.read_vector_attribute('RibbonFacing', name))
        positions = list(cache.read_position_attribute('Position', name))
        widths = list(cache.read_float_attribute('RibbonWidth', name))
        assert facing and positions and widths
        report = {'particles': len(positions), 'facing_error': max((v-axis).length() for v in facing),
                  'off_path_cm': max(abs(p.y)+abs(p.z-300) for p in positions), 'width_min': min(widths), 'width_max': max(widths)}
        assert report['facing_error'] < .01, report
        assert report['off_path_cm'] < .1, report
        report['status'] = 'passed'
    except Exception:
        report['status'] = 'failed'
        report['error'] = traceback.format_exc()
    finally:
        component.destroy_component(component)
        Path(unreal.Paths.project_saved_dir(), 'KatanaRibbonGeometry.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        print('RIBBON_GEOMETRY', report)
handle = unreal.register_slate_post_tick_callback(verify)
