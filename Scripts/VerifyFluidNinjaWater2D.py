"""Interactive rendering/lifecycle smoke test, limited to the new demo map."""
import unreal, time, json, traceback
from pathlib import Path
MAP='/Game/FluidNinjaLive/Cpp/Water2D/NinjaLive_Water2D_Demo'
OUT=Path(unreal.Paths.project_dir())/'Saved/Water2DTests/runtime.json'
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert level.load_level(MAP)
world=editor.get_editor_world()
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
water=[a for a in actors.get_all_level_actors() if a.get_class().get_name()=='BP_Water2D_C']
assert len(water)==3
components=[a.get_editor_property('NinjaLiveComponent') for a in water]
for c in components:
    c.set_editor_property('bEnableEditorPreview',False)
    c.set_editor_property('bEditorPreviewBrush',False)
    c.set_editor_property('bEnableEditorPreview',True)
editor.set_level_viewport_camera_info(unreal.Vector(0,0,1500),unreal.Rotator(pitch=-90,yaw=-90,roll=0))
# Keep this isolated numerical demo from spawning the production player's character.
world.get_world_settings().set_editor_property('default_game_mode',unreal.GameModeBase.static_class())
assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
performance=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old_throttle=performance.get_editor_property('bThrottleCPUWhenNotForeground')
performance.set_editor_property('bThrottleCPUWhenNotForeground',False)
result={'status':'running','checks':[]}
start=time.monotonic(); checkpoint=start; phase=0; busy=False; initial=[]; ticks=[]; callback=None

def save(check):
    result['checks'].append(check)
    OUT.parent.mkdir(parents=True,exist_ok=True)
    OUT.write_text(json.dumps(result,indent=2),encoding='utf-8')

def sample(c,w):
    rt=c.get_density_render_target()
    assert rt, 'Missing water RT'
    data=unreal.RenderingLibrary.read_render_target_raw_pixel_area(w,rt,0,0,rt.size_x,rt.size_y,False)
    assert len(data)==rt.size_x*rt.size_y, 'Incomplete GPU readback'
    mass=sum(p.r for p in data)
    assert mass>0.1, 'CPU state was not uploaded to GPU'
    assert all(-0.00001<=p.r<=1.00001 for p in data), 'Invalid water fraction'
    return {'mass':mass,'center_v':sum(p.r*(i//rt.size_x) for i,p in enumerate(data))/mass,'volume':c.get_water_volume()}

def tick(dt):
    global phase,checkpoint,busy,initial,ticks
    if busy:return
    busy=True
    try:
        now=time.monotonic()
        assert now-start<180,'Water runtime test timeout at phase '+str(phase)
        if phase==0:
            if not all(c.get_editor_property('bEditorPreviewRunning') and c.get_editor_property('EditorPreviewSteps')>=2 for c in components):return
            initial=[sample(c,world) for c in components]
            ticks=[c.get_editor_property('EditorPreviewSteps') for c in components]
            result['initial']=initial
            phase=1
            save('All three water components initialize and upload nonzero bounded GPU textures')
        elif phase==1:
            if not all(c.get_editor_property('EditorPreviewSteps')>=n+90 for c,n in zip(components,ticks)):return
            final=[sample(c,world) for c in components]
            result['after_90_steps']=final
            for a,b in zip(initial,final):assert abs(a['mass']-b['mass'])<a['mass']*0.0002,'Water volume drift'
            assert final[1]['center_v']>initial[1]['center_v']+2,'Falling water did not move downward'
            result['after_90_steps']=final
            assert MAP not in [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
            for a,c in zip(water,components):assert a.get_editor_property('TraceMesh').get_material(0)==c.get_editor_property('MI_Output')
            for c in components:c.set_editor_property('bEnableEditorPreview',False)
            phase=2;checkpoint=now
            save('Editor GPU state evolves under gravity, conserves volume, original surfaces use water MIDs, map stays clean')
        elif phase==2:
            if now-checkpoint<1:return
            for c in components:
                assert c.get_density_render_target() is None
                c.set_editor_property('bEnableEditorPreview',True)
            assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
            level.editor_request_begin_play()
            phase=3;checkpoint=now
            save('Preview stops and releases water resources, then saves cleanly')
        elif phase==3:
            game=editor.get_game_world()
            if not game or now-checkpoint<6:return
            live=[a for a in unreal.GameplayStatics.get_all_actors_of_class(game,unreal.FluidNinjaCppActor) if a.get_class().get_name()=='BP_Water2D_C']
            assert len(live)==3
            for a in live:
                c=a.get_editor_property('NinjaLiveComponent')
                assert c.get_editor_property('InitDone')
                sample(c,game)
                assert a.get_editor_property('TraceMesh').get_material(0)==c.get_editor_property('MI_Output')
            assert all(not c.get_editor_property('bEditorPreviewRunning') for c in components)
            level.editor_request_end_play()
            phase=4;checkpoint=now
            save('PIE has three initialized water actors with GPU data; editor simulation is paused')
        elif phase==4:
            if editor.get_game_world() or now-checkpoint<2:return
            if not all(c.get_editor_property('bEditorPreviewRunning') for c in components):return
            result['status']='passed'
            save('Water preview resumes after PIE')
            unreal.unregister_slate_post_tick_callback(callback)
            performance.set_editor_property('bThrottleCPUWhenNotForeground',old_throttle)
            unreal.log('FLUIDNINJA_WATER_RUNTIME_PASSED')
    except Exception:
        result['status']='failed';result['error']=traceback.format_exc()
        save('Failure')
        unreal.unregister_slate_post_tick_callback(callback)
        performance.set_editor_property('bThrottleCPUWhenNotForeground',old_throttle)
        level.editor_request_end_play()
        unreal.log_error(result['error'])
    finally:busy=False

callback=unreal.register_slate_post_tick_callback(tick)
save('Started')
