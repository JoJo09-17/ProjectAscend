import unreal,time
from pathlib import Path
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world=editor.get_editor_world()
assert world and world.get_name()=='NinjaLive_Water2D_Demo'
camera=next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.CameraActor))
camera.set_actor_rotation(unreal.Rotator(pitch=-90,yaw=-90,roll=0),False)
editor.set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/FluidNinjaLive/Cpp/Water2D/NinjaLive_Water2D_Demo')
settings=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old=settings.get_editor_property('bThrottleCPUWhenNotForeground')
settings.set_editor_property('bThrottleCPUWhenNotForeground',False)
started=time.monotonic(); task=None; callback=None
def tick(dt):
    global task
    try:
        elapsed=time.monotonic()-started
        if elapsed>60:raise RuntimeError('Water screenshot timed out')
        if task is None and elapsed>1:
            path=str((Path(unreal.Paths.project_dir())/'Saved/Water2DTests/Water2D_Demo.png').resolve())
            task=unreal.AutomationLibrary.take_high_res_screenshot(1600,900,path,camera)
            assert task.is_valid_task()
        elif task is not None and task.is_task_done():
            unreal.unregister_slate_post_tick_callback(callback)
            settings.set_editor_property('bThrottleCPUWhenNotForeground',old)
            unreal.log('WATER_SCREENSHOT_READY')
    except Exception as error:
        unreal.unregister_slate_post_tick_callback(callback)
        settings.set_editor_property('bThrottleCPUWhenNotForeground',old)
        unreal.log_error(str(error))
callback=unreal.register_slate_post_tick_callback(tick)
