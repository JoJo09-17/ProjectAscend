"""Read actual Niagara particle positions at two separated component origins."""
import unreal,time,json,traceback
from pathlib import Path
system=unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_ThunderParticles019')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
origins=[unreal.Vector(1000,2000,500),unreal.Vector(2000,2000,500)]
components=[unreal.NiagaraFunctionLibrary.spawn_system_at_location(world,system,p,auto_destroy=False,auto_activate=False) for p in origins]
assert all(components)
started=time.monotonic()
prepared=False
def verify(dt):
    global prepared,started
    if time.monotonic()-started<(.05 if prepared else 3):return
    if not prepared:
        for component,origin in zip(components,origins):
            component.set_force_solo(True)
            component.activate(True)
            # The Cascade fragments spawn per distance; a stationary emitter correctly emits none.
            for step in range(12):
                component.set_world_location(origin+unreal.Vector(step*8,0,0),False,False)
                component.advance_simulation(1,1/60)
        prepared=True;started=time.monotonic()
        return
    unreal.unregister_slate_post_tick_callback(handle)
    report={'status':'running','emitters':{}}
    try:
        samples=[]
        for component in components:
            cache=unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(component)
            result=unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(cache,unreal.NiagaraSimCacheCreateParameters(),component)
            cache=result[1] if isinstance(result,tuple) else result
            assert cache and cache.get_num_frames()>0
            samples.append({str(name):list(cache.read_position_attribute('Position',name)) for name in cache.get_emitter_names()})
        for name,positions in samples[0].items():
            other=samples[1][name]
            if not positions and not other:continue
            assert positions and other,(name,'Only one origin produced particles')
            a=sum(positions,unreal.Vector())/len(positions)
            b=sum(other,unreal.Vector())/len(other)
            error=((b-a)-(origins[1]-origins[0])).length()
            distance=(a-origins[0]).length()
            report['emitters'][name]={'counts':[len(positions),len(other)],'translation_error_cm':error,'centroid_distance_from_source_cm':distance}
            assert error<100,(name,'Particles did not follow the component origin',error)
            assert distance<250,(name,'Particles spawned away from component',distance)
        assert report['emitters'],'No particle layer produced positions'
        report['status']='passed'
    except Exception:
        report.update(status='failed',error=traceback.format_exc())
    finally:
        for component in components:component.destroy_component(component)
        Path(unreal.Paths.project_saved_dir(),'ThunderParticleOrigin.json').write_text(json.dumps(report,indent=2),encoding='utf8')
        print('THUNDER_PARTICLE_ORIGIN',report)
handle=unreal.register_slate_post_tick_callback(verify)
