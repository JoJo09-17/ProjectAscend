"""Run inside the UE editor. Capture actual FLIP surface RTs without changing level assets."""
import math
import time
import traceback
from pathlib import Path
import unreal

def capture_flip_frames():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = actors.spawn_actor_from_class(unreal.load_class(None, '/Game/FluidNinjaLive/Cpp/Water2D/BP_Water2D.BP_Water2D_C'),
                                          unreal.Vector(0, 0, 30000), transient=True)
    component = actor.get_editor_property('NinjaLiveComponent')
    preset = unreal.new_object(unreal.FluidNinjaWaterPreset, outer=actor)
    component.set_editor_property('WaterPreset', preset)
    component.set_editor_property('SimulationMode', next(getattr(unreal.FluidNinjaSimulationMode,n) for n in dir(unreal.FluidNinjaSimulationMode) if n.isupper() and 'FLIP' in n))
    component.initialize_simulation()
    folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'FlipPixelParity'
    folder.mkdir(exist_ok=True)
    frames = [(look, n, False) for look in ('MINT','AZURE','REALISTIC') for n in (1,16,30,66,80)]
    frames += [(look, n, True) for look in ('MINT','AZURE') for n in (2,19,34)]
    # Fixed orthographic camera for a second check through the scene renderer.
    mesh = component.get_editor_property('TraceMeshComponent')
    mesh.set_visibility(True)
    mesh.set_hidden_in_game(False)
    mesh.set_world_rotation(unreal.Rotator(), False, False)
    mesh.set_world_scale3d(unreal.Vector(8,3.6,1))
    center, extent, _ = unreal.SystemLibrary.get_component_bounds(mesh)
    camera = actors.spawn_actor_from_class(unreal.SceneCapture2D, center + unreal.Vector(0,0,2000),
                                             unreal.Rotator(pitch=-90,yaw=-90), transient=True)
    view = camera.capture_component2d
    scene_rt = unreal.RenderingLibrary.create_render_target2d(actor,800,360,unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    view.texture_target = scene_rt
    view.projection_type = unreal.CameraProjectionMode.ORTHOGRAPHIC
    view.ortho_width = extent.x*2
    view.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    view.capture_every_frame = False
    view.capture_on_movement = False
    view.primitive_render_mode = unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST
    view.show_only_actor_components(actor)
    view.set_editor_property("show_flag_settings", [unreal.EngineShowFlagsSetting(show_flag_name=k,enabled=False)
        for k in ('TemporalAA','AntiAliasing','EyeAdaptation','Grain','Tonemapper','Fog','Atmosphere','SkyLighting')])
    material = mesh.get_material(0)
    view.capture_scene()
    def pose(n):
        return unreal.Vector2D(.30+n/180, .45+.08*math.sin(n/8))
    def actions():
        yield 4
        for name, frame, held in frames:
            tag = name+'_HELD' if held else name
            preset.set_editor_property('bFlipHeldFrames',held)
            component.reset_simulation()
            preset.set_editor_property('FlipLook', getattr(unreal.FluidNinjaFlipLook, name))
            for i in range(frame):
                if i < 18:
                    component.inject_line_uv(pose(max(0,i-1)), pose(i), unreal.Vector2D(), .04, 1)
                component.step_simulation(1/60)
            yield 6.0
            rt=component.get_flip_surface_texture()
            assert rt and rt.size_x==800 and rt.size_y==360
            unreal.RenderingLibrary.export_render_target(actor, rt, str(folder), f'{tag}_{frame}.png')
            if frame == 16:
                reference_path = folder/f'{name}_{frame}_reference.png'
                reference = unreal.RenderingLibrary.import_file_as_texture2d(actor,str(reference_path))
                assert reference, f'Generate reference images with Compare.py --reference-only first: {reference_path}'
                # Both images pass through the same mesh, sampler, alpha blend and camera.
                # Warm the capture and let texture/material updates reach the render thread.
                for source, suffix in ((reference,'scene_reference'), (rt,'scene')):
                    material.set_texture_parameter_value('SlateUI',source)
                    yield .5
                    view.capture_scene()
                    yield .5
                    view.capture_scene()
                    yield .5
                    unreal.RenderingLibrary.export_render_target(actor,scene_rt,str(folder),f'{name}_{frame}_{suffix}.png')
        unreal.log('FLIP_PARITY_CAPTURE_COMPLETE')
    seq=actions()
    wait_until=time.monotonic()
    def tick(dt):
        nonlocal wait_until
        try:
            if time.monotonic()<wait_until:return
            wait_until=time.monotonic()+next(seq)
        except Exception as error:
            if not isinstance(error,StopIteration):unreal.log_error(traceback.format_exc())
            unreal.unregister_slate_post_tick_callback(handle)
            actors.destroy_actor(camera)
            actors.destroy_actor(actor)
    handle=unreal.register_slate_post_tick_callback(tick)
capture_flip_frames()
