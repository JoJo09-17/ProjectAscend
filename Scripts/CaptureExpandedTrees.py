import unreal
import time
from pathlib import Path
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors.set_selected_level_actors([])
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
target=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendCompositionActor) and a.actor_has_tag('AscendComposition_SkyCity_v1'))
center=target.get_actor_location()
editor.set_level_viewport_camera_info(center+unreal.Vector(1450,-1750,1450),unreal.Rotator(pitch=-32,yaw=130,roll=0))
unreal.SystemLibrary.execute_console_command(editor.get_editor_world(),'ShowFlag.Volumes 0')
unreal.SystemLibrary.execute_console_command(editor.get_editor_world(),'ShowFlag.Collision 0')
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_invalidate_viewports()
hidden=[]
for actor in actors.get_all_level_actors():
    for comp in actor.get_components_by_class(unreal.ShapeComponent):
        if comp.is_visible():
            hidden.append(comp);comp.set_visibility(False)
out=Path(unreal.Paths.project_saved_dir()).resolve()/'Composition/SkyCity/ExpandedTreesClose.png'
camera=actors.spawn_actor_from_class(unreal.CameraActor,center+unreal.Vector(1450,-1750,1350))
camera.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(),center+unreal.Vector(0,0,200)),False)
camera.camera_component.set_field_of_view(55.)
started=time.time()
def finish(delta):
    if (out.exists() and out.stat().st_mtime>=started) or time.time()-started>20:
        for comp in hidden:comp.set_visibility(True)
        actors.destroy_actor(camera)
        unreal.unregister_slate_post_tick_callback(handle)
handle=unreal.register_slate_post_tick_callback(finish)
print(unreal.AutomationLibrary.take_high_res_screenshot(1600,900,str(out),camera=camera))
