"""In-place editor simulation lifecycle and GPU-buffer test; leaves the demo open."""
import json
import time
import gc
import traceback
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
OUT=ROOT/'Saved/FluidNinjaMigration/editor-preview.json'
MAP='/Game/FluidNinjaLive/Cpp/EditorPreview/NinjaLive_EditorPreview'
SOURCE='/Game/FluidNinjaLive/Cpp/Performance/Perf_NinjaLive1_Native'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
performance=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old_background_throttle=performance.get_editor_property('bThrottleCPUWhenNotForeground')
assert unreal.EditorAssetLibrary.does_asset_exist(MAP), 'Prepare the dedicated map in a separate commandlet before this interactive test'
assert level.load_level(MAP)
world=editor.get_editor_world()
source=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.FluidNinjaCppActor))
authored_count=len([a for a in actors.get_all_level_actors() if isinstance(a,unreal.FluidNinjaCppActor)])
camera=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.CameraActor))
editor.set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
source.set_editor_property('bEnableEditorPreview',False)
source.set_editor_property('bEnableEditorPreview',True)
source.set_editor_property('bEditorPreviewBrush',True)
source.set_editor_property('EditorPreviewFPS',30)
assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
original_material=source.get_editor_property('TraceMesh').get_material(0)
original_resolution=source.get_editor_property('NinjaLiveComponent').get_editor_property('ResolutionX')
result={'status':'running','phase':0,'checks':[]}
started=time.monotonic()
phase=0
checkpoint=started
first=None
steps=0
callback=None
in_tick=False
realtime_keys=[]

def restore_test_settings():
    for key in realtime_keys:
        level.editor_set_viewport_realtime(True,key)
    realtime_keys.clear()
    performance.set_editor_property('bThrottleCPUWhenNotForeground',old_background_throttle)

def record(check):
    result['checks'].append(check)
    result['phase']=phase
    OUT.write_text(json.dumps(result,indent=2),encoding='utf-8')

def pixels():
    rt=source.get_editor_property('EditorPreviewDensity')
    assert rt
    values=unreal.RenderingLibrary.read_render_target_raw_pixel_area(world,rt,0,0,rt.size_x-1,rt.size_y-1,False)
    return [(v.r,v.g,v.b,v.a) for v in values]

def tick(delta):
    global phase,checkpoint,first,steps,source,world,camera,in_tick
    if in_tick: return
    in_tick=True
    try:
        now=time.monotonic()
        assert now-started<240, 'Preview test timeout in phase '+str(phase)
        if phase==0:
            if not source.get_editor_property('bEditorPreviewRunning') or source.get_editor_property('EditorPreviewSteps')<45: return
            assert editor.get_game_world() is None, 'Unexpected PIE'
            first=pixels()
            assert sum(abs(c) for p in first for c in p[:3])>0.01, 'Preview buffer remained black'
            steps=source.get_editor_property('EditorPreviewSteps')
            phase=1
            record('Editor world ticks and GPU buffer is nonzero without PIE')
        elif phase==1:
            if source.get_editor_property('EditorPreviewSteps')<steps+45: return
            second=pixels()
            assert len(first)==len(second)
            difference=sum(abs(a-b) for p,q in zip(first,second) for a,b in zip(p,q))
            assert difference>0.01, 'GPU buffer is not evolving'
            result['buffer_l1_change']=difference
            component=source.get_editor_property('NinjaLiveComponent')
            assert component.get_editor_property('InitDone'), 'Authored component is not simulating'
            assert component.get_density_render_target()==source.get_editor_property('EditorPreviewDensity')
            assert source.get_editor_property('TraceMesh').get_material(0)==component.get_editor_property('MI_Output')
            assert len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.FluidNinjaCppActor))==authored_count, 'Preview spawned an actor'
            assert not source.is_temporarily_hidden_in_editor(), 'Authored actor was hidden'
            assert MAP not in [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()], 'Preview dirtied the map'
            phase=2
            source.set_editor_property('bEnableEditorPreview',False)
            checkpoint=now
            record('GPU evolves on authored component and mesh, no additional/hidden actor, map remains clean')
        elif phase==2:
            if now-checkpoint<1: return
            assert not source.get_editor_property('bEditorPreviewRunning')
            assert source.get_editor_property('EditorPreviewDensity') is None
            assert not source.get_editor_property('NinjaLiveComponent').get_editor_property('InitDone')
            assert source.get_editor_property('TraceMesh').get_material(0)==original_material
            source.set_editor_property('bEnableEditorPreview',True)
            phase=3
            record('Disable releases buffers and restores authored component/material')
        elif phase==3:
            if not source.get_editor_property('bEditorPreviewRunning'): return
            assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
            assert not source.get_editor_property('bEditorPreviewRunning'), 'Save did not clean preview'
            phase=4
            checkpoint=now
            record('Pre-save cleanup succeeds')
        elif phase==4:
            if now-checkpoint<2 or not source.get_editor_property('bEditorPreviewRunning'): return
            level.editor_request_begin_play()
            phase=5
            checkpoint=now
            record('Preview resumes after save; beginning PIE')
        elif phase==5:
            game=editor.get_game_world()
            if not game or now-checkpoint<8: return
            assert not source.get_editor_property('bEditorPreviewRunning')
            live=unreal.GameplayStatics.get_all_actors_of_class(game,unreal.FluidNinjaCppActor)
            assert len(live)==authored_count, 'Temporary preview actor leaked into PIE'
            assert live[0].get_editor_property('NinjaLiveComponent').get_editor_property('InitDone')
            level.editor_request_end_play()
            phase=6
            checkpoint=now
            record('PIE has only authored actor, preview paused, runtime initialized')
        elif phase==6:
            if editor.get_game_world() or now-checkpoint<2 or not source.get_editor_property('bEditorPreviewRunning'): return
            realtime_keys.extend(level.get_viewport_config_keys())
            for key in realtime_keys:
                level.editor_set_viewport_realtime(False,key)
            phase=7
            checkpoint=now
            record('Preview resumes after PIE')
        elif phase==7:
            if now-checkpoint<3: return
            assert not source.get_editor_property('bEditorPreviewRunning'), 'Realtime disabled but preview is still running'
            for key in realtime_keys:
                level.editor_set_viewport_realtime(True,key)
            realtime_keys.clear()
            source=None
            world=None
            camera=None
            gc.collect()
            assert level.load_level(MAP)
            world=editor.get_editor_world()
            source=next(a for a in actors.get_all_level_actors() if a.get_class().get_name()=='BP_Level01_NinjaLive1_Cpp_C')
            phase=8
            checkpoint=now
            record('Non-realtime stops simulation; reloading map')
        elif phase==8:
            if now-checkpoint<2 or not source.get_editor_property('bEditorPreviewRunning'): return
            live=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.FluidNinjaCppActor)
            assert len(live)==authored_count, 'In-place preview changed actor count'
            assert source.get_editor_property('EditorPreviewSteps')>0
            source.get_editor_property('NinjaLiveComponent').set_editor_property('ResolutionX',original_resolution+16)
            phase=9
            checkpoint=now
            record('Reload preserves preview setting, no proxy actor; testing component edit')
        elif phase==9:
            if now-checkpoint<2 or not source.get_editor_property('bEditorPreviewRunning'): return
            assert source.get_editor_property('EditorPreviewDensity').size_x==original_resolution+16, 'Component edit was lost on rebuild'
            source.set_editor_property('bEnableEditorPreview',False)
            phase=10
            checkpoint=now
        elif phase==10:
            if now-checkpoint<1: return
            component=source.get_editor_property('NinjaLiveComponent')
            assert component.get_editor_property('ResolutionX')==original_resolution+16, 'Stop rolled back user edit'
            component.set_editor_property('ResolutionX',original_resolution)
            source.set_editor_property('bEnableEditorPreview',True)
            assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP)
            phase=11
            checkpoint=now
            record('Parameter edit drives new GPU resolution and survives preview stop; restored test value')
        elif phase==11:
            if now-checkpoint<2 or not source.get_editor_property('bEditorPreviewRunning'): return
            assert source.get_editor_property('EditorPreviewDensity').size_x==original_resolution
            result['status']='passed'
            record('In-place simulation resumes after final save with original resolution')
            unreal.unregister_slate_post_tick_callback(callback)
            restore_test_settings()
            unreal.log('FLUIDNINJA_EDITOR_PREVIEW_PASSED')
    except Exception as error:
        result['status']='failed'
        result['error']=traceback.format_exc()
        record('Failure')
        unreal.unregister_slate_post_tick_callback(callback)
        restore_test_settings()
        level.editor_request_end_play()
        unreal.log_error(str(error))
    finally:
        in_tick=False

performance.set_editor_property('bThrottleCPUWhenNotForeground',False)
callback=unreal.register_slate_post_tick_callback(tick)
record('Started')
