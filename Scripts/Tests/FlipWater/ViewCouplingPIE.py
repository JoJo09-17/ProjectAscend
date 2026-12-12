"""Open the live DevelopmentMap comparison camera and capture both reconstructed water surfaces."""
import unreal as u
from pathlib import Path
import time,traceback
lev=u.get_editor_subsystem(u.LevelEditorSubsystem)
ed=u.get_editor_subsystem(u.UnrealEditorSubsystem)
out=Path(u.Paths.project_saved_dir(),'FlipCouplingAB').resolve()
settings=u.get_default_object(u.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old=settings.get_editor_property('bThrottleCPUWhenNotForeground')
settings.set_editor_property('bThrottleCPUWhenNotForeground',False)
state={}
started=time.monotonic()
def cap_tick(_):
 try:
    assert time.monotonic()-started<60
    w=ed.get_game_world()
    if not w:return
    pc=u.GameplayStatics.get_player_controller(w,0)
    actors=sorted(u.GameplayStatics.get_all_actors_of_class(w,u.AscendFlipCouplingProbe),key=lambda a:a.get_editor_property('velocity_feedback'))
    if len(actors)!=2 or not pc:return
    if 'cap' not in state:
        tr=u.Transform(location=u.Vector(440,1570,900),rotation=u.Rotator(pitch=-90))
        a=u.get_default_object(u.GameplayStatics).call_method('BeginDeferredActorSpawnFromClass',args=(w,u.SceneCapture2D,tr,u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        u.get_default_object(u.GameplayStatics).call_method('FinishSpawningActor',args=(a,tr,u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        cap=a.get_component_by_class(u.SceneCaptureComponent2D)
        cap.projection_type=u.CameraProjectionMode.ORTHOGRAPHIC
        cap.ortho_width=560
        cap.primitive_render_mode=u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST
        cap.show_only_actors=actors
        rt=u.RenderingLibrary.create_render_target2d(w,1560,760,u.TextureRenderTargetFormat.RTF_RGBA8)
        cap.texture_target=rt
        cap.capture_source=u.SceneCaptureSource.SCS_FINAL_COLOR_LDR
        cap.capture_every_frame=True
        gp=u.get_default_object(u.GameplayStatics)
        scale=u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        cam=gp.call_method('BeginDeferredActorSpawnFromClass',args=(w,u.CameraActor,tr,u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,scale))
        gp.call_method('FinishSpawningActor',args=(cam,tr,scale))
        lens=cam.get_component_by_class(u.CameraComponent)
        lens.set_projection_mode(u.CameraProjectionMode.ORTHOGRAPHIC)
        lens.set_ortho_width(560)
        pc.set_view_target_with_blend(cam,0)
        hud=pc.get_hud()
        if hud: hud.set_actor_hidden_in_game(True)
        state.update(cap=cap,rt=rt,actors=actors,cam=cam)
    t=u.GameplayStatics.get_time_seconds(w)
    if t<3 or not 1.03<t%3<1.20:return
    state['cap'].capture_scene()
    u.RenderingLibrary.export_render_target(w,state['rt'],str(out),'PIE_SolverSurface.png')
    state['cap'].capture_every_frame=False
    (out/'PIE_capture_time.txt').write_text(str(t))
    u.SystemLibrary.execute_console_command(w,'HighResShot 1 filename=' + str(out/'PIE_SolverViewport.png').replace(chr(92),'/'),pc)
 except Exception:
    (out/'PIE_solver_error.txt').write_text(traceback.format_exc())
 else:
    if 'rt' not in state:return
 settings.set_editor_property('bThrottleCPUWhenNotForeground',old)
 u.unregister_slate_post_tick_callback(u._abcap)
 if 'cam' not in state:lev.editor_request_end_play()
assert 'DevelopmentMap.' in ed.get_editor_world().get_path_name()
u._abcap=u.register_slate_post_tick_callback(cap_tick)
if not ed.get_game_world():lev.editor_request_begin_play()




