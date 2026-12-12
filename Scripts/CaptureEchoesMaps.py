"""Capture the currently open recovered level from its authored overview camera."""
import unreal,time,json
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps'
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world=editor.get_editor_world();assert world.get_name().startswith('L_Echoes_')
camera=next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if a.get_actor_label()=='Overview_Camera')
opts=json.loads((out/'capture_options.json').read_text()) if (out/'capture_options.json').exists() else {}
if opts.get('camera'):
    camera=next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if a.get_actor_label()==opts['camera'])
editor.set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old=perf.get_editor_property('bThrottleCPUWhenNotForeground');perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
started=time.monotonic();task=None;callback=None
def tick(dt):
    global task
    try:
        elapsed=time.monotonic()-started
        if elapsed>150:raise RuntimeError('Screenshot timeout')
        if task is None and elapsed>opts.get('delay',12):
            filename=str(out/(opts.get('name',world.get_name())+'.png'))
            task=unreal.AutomationLibrary.take_high_res_screenshot(1920,1080,filename,camera)
            assert task.is_valid_task()
        elif task is not None and task.is_task_done():
            unreal.unregister_slate_post_tick_callback(callback)
            perf.set_editor_property('bThrottleCPUWhenNotForeground',old)
            unreal.log('ECHOES_SCREENSHOT_READY '+world.get_name())
    except Exception as exc:
        unreal.unregister_slate_post_tick_callback(callback);perf.set_editor_property('bThrottleCPUWhenNotForeground',old)
        unreal.log_error(str(exc))
callback=unreal.register_slate_post_tick_callback(tick)
