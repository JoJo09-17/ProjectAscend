import unreal,time,json
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps'
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
shots=[('L_Echoes_Forest_Prologue_02','Overview_Camera','L_Echoes_Forest_Prologue_02'),
       ('L_Echoes_Forest_Prologue_02','Camera_Clearing','Forest_Clearing_Detail'),
       ('L_Echoes_AssetShowcase','Camera_props','Showcase_Props_Detail'),
       ('L_Echoes_AssetShowcase','Camera_textures_ui','Showcase_Textures_Detail'),
       ('L_Echoes_AssetShowcase','Overview_Camera','L_Echoes_AssetShowcase')]
perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old=perf.get_editor_property('bThrottleCPUWhenNotForeground');perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
index=0;task=None;ready=0;camera=None;callback=None;completed=[]
def begin():
    global ready,camera
    name,label,filename=shots[index]
    if editor.get_editor_world().get_name()!=name:assert levels.load_level('/Game/ArtAsset/EchoesDemo/Maps/'+name)
    camera=next(a for a in actors.get_all_level_actors() if a.get_actor_label()==label)
    editor.set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
    levels.editor_set_viewport_realtime(True)
    ready=time.monotonic()+5
def tick(dt):
    global task,index
    try:
        if task is None and time.monotonic()>ready:
            task=unreal.AutomationLibrary.take_high_res_screenshot(1920,1080,str(out/(shots[index][2]+'.png')),camera)
            assert task.is_valid_task()
        elif task is not None and task.is_task_done():
            completed.append(shots[index][2]);index+=1;task=None
            if index==len(shots):
                unreal.unregister_slate_post_tick_callback(callback)
                perf.set_editor_property('bThrottleCPUWhenNotForeground',old)
                assert unreal.EditorLoadingAndSavingUtils.save_map(editor.get_editor_world(),'/Game/ArtAsset/EchoesDemo/Maps/L_Echoes_AssetShowcase')
                (out/'screenshots.json').write_text(json.dumps({'completed':completed},indent=2))
                unreal.log('ECHOES_FINAL_SCREENSHOTS_READY')
            else:begin()
    except Exception as exc:
        unreal.unregister_slate_post_tick_callback(callback);perf.set_editor_property('bThrottleCPUWhenNotForeground',old)
        unreal.log_error(str(exc))
begin();callback=unreal.register_slate_post_tick_callback(tick)
