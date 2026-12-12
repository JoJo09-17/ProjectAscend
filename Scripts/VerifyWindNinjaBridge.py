"""Editor GPU smoke test: one Motor affects every live NinjaCpp canvas mode.

Run through Scripts/RunEditorPython.py. All spawned actors are temporary and removed.
"""
import unreal
import time

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
temporary = []
base = unreal.Vector(80000, 80000, 1500)


def spawn(cls, position, label):
    actor = editor.spawn_actor_from_class(cls, position)
    assert actor, label
    actor.set_actor_label(label)
    temporary.append(actor)
    return actor


def painter_pixel(component):
    targets = component.get_editor_property('render_targets_map')
    # Smoke consumes the wind-composed scratch once; its persistent painter
    # deliberately contains only the original brush input.
    painter = (component.get_wind_input_render_target()
               if not component.get_editor_property('SimplePainterMode') else None)
    painter = painter or targets.get('RT_Painter')
    assert painter, ('RT_Painter missing', targets)
    return unreal.RenderingLibrary.read_render_target_raw_pixel(
        world, painter, painter.get_editor_property('size_x') // 2,
        painter.get_editor_property('size_y') // 2)


try:
    motor_actor = spawn(unreal.AscendWindMotorActor, base, '__WindNinjaMotor__')
    motor = motor_actor.get_editor_property('motor')
    motor.set_editor_property('radius', 4500.0)
    motor.set_editor_property('strength', 5000.0)
    motor.set_editor_property('edge_falloff', 0.5)
    motor.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
    print('NINJA_MOTOR', 'position', motor_actor.get_actor_location(),
          'profile', motor.get_editor_property('profile'),
          'radius', motor.get_editor_property('radius'),
          'strength', motor.get_editor_property('strength'))
    blocker_actor = spawn(unreal.AscendWindMotorActor, base, '__WindNinjaBlocker__')
    blocker = blocker_actor.get_editor_property('motor')
    blocker.set_editor_property('radius', 4500.0)
    blocker.set_editor_property('motor_type', unreal.AscendWindMotorType.BLOCKER)
    blocker.set_editor_property('bEnabled', False)

    for index, (name, preset_path) in enumerate([
        ('SmokeFireA', '/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default'),
        ('SmokeFireB', '/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default'),
        ('SimplePainter', '/Game/FluidNinjaLive/Presets/DA_NinjaLive_SimplePainter0'),
    ]):
        actor = spawn(unreal.FluidNinjaCppActor,
                      base + unreal.Vector(0, index * 900, 0), '__WindNinja' + name + '__')
        component = actor.get_editor_property('ninja_live_component')
        component.set_editor_property('default_preset_asset', unreal.load_asset(preset_path))
        if name == 'SimplePainter':
            component.set_editor_property('SimplePainterMode', True)
        component.set_editor_property('bReceiveWindMotors', True)
        component.initialize_simulation()
        assert component.get_editor_property('init_done'), name
        if name == 'SmokeFireA':
            component.set_editor_property('UsePAINTER_V2_ToTrackObjects', False)
            component.set_editor_property('EnablePainterDoubleBuffering', False)
        mesh = actor.get_editor_property('trace_mesh')
        print('NINJA_CANVAS', name, 'actor', actor.get_actor_location(),
              'mesh', mesh.get_world_location(), 'scale', mesh.get_world_scale(),
              'local_bounds', mesh.get_local_bounds(), 'rotation', mesh.get_world_rotation())
        before = painter_pixel(component)
        component.step_simulation(.016)
        time.sleep(.2)
        after = painter_pixel(component)
        count = component.get_editor_property('LastWindMotorCount')
        print('NINJA_WIND_SMOKE', name, 'simple', component.get_editor_property('simple_painter_mode'),
              'v2', component.get_editor_property('use_painter_v2_to_track_objects'),
              'double', component.get_editor_property('enable_painter_double_buffering'),
              'motors', count, 'before', before, 'after', after)
        assert count == 1, (name, count)
        assert after.r > before.r + .02, (name, before, after)
        assert abs(after.b - before.b) < .01, (name, before, after)
        if name == 'SimplePainter':
            output = component.get_density_render_target()
            public_pixel = unreal.RenderingLibrary.read_render_target_raw_pixel(
                world, output, output.get_editor_property('size_x') // 2,
                output.get_editor_property('size_y') // 2)
            print('NINJA_SIMPLE_PUBLIC_OUTPUT', public_pixel)
            assert public_pixel.r > .02, public_pixel
        blocker.set_editor_property('bEnabled', True)
        component.step_simulation(.016)
        blocked = painter_pixel(component)
        print('NINJA_WIND_BLOCKED', name, 'motors', component.get_editor_property('LastWindMotorCount'),
              'velocity', blocked)
        assert component.get_editor_property('LastWindMotorCount') == 2
        assert abs(blocked.r) < .01, (name, blocked)
        if name == 'SmokeFireA':
            blocker.set_editor_property('shape', unreal.AscendWindMotorShape.BOX)
            blocker.set_editor_property('box_extent', unreal.Vector(300, 300, 300))
            component.step_simulation(.016)
            boxed = painter_pixel(component)
            print('NINJA_WIND_BOX_BLOCKED', boxed)
            assert abs(boxed.r) < .01, boxed
            blocker.set_editor_property('shape', unreal.AscendWindMotorShape.SPHERE)
        blocker.set_editor_property('bEnabled', False)
        if name == 'SmokeFireA':
            motor_actor.set_actor_location(base + unreal.Vector(-25, 0, 0), False, False)
            motor.set_editor_property('motor_type', unreal.AscendWindMotorType.OMNI)
            component.step_simulation(.016)
            omni = painter_pixel(component)
            print('NINJA_WIND_OMNI', omni)
            assert omni.r > .02, omni
            motor.set_editor_property('motor_type', unreal.AscendWindMotorType.VORTEX)
            motor_actor.set_actor_rotation(unreal.Rotator(pitch=90, yaw=0, roll=0), False)
            component.step_simulation(.016)
            vortex = painter_pixel(component)
            print('NINJA_WIND_VORTEX', vortex)
            assert abs(vortex.g) > .02, vortex
            motor.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
            motor_actor.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
            motor_actor.set_actor_location(base, False, False)

    water = spawn(unreal.FluidNinjaCppActor, base + unreal.Vector(0, 2800, 0), '__WindNinjaWater__')
    component = water.get_editor_property('ninja_live_component')
    component.set_editor_property('simulation_mode', unreal.FluidNinjaSimulationMode.SIDE_VIEW_WATER)
    component.set_editor_property('bReceiveWindMotors', True)
    component.initialize_simulation()
    assert component.get_editor_property('init_done'), 'water init'
    water_rt = component.get_density_render_target()
    scan = [(int(water_rt.get_editor_property('size_x') * u), int(water_rt.get_editor_property('size_y') * v))
            for u in (.1, .25, .5, .75, .9) for v in (.1, .25, .5, .75, .9)]
    pixels_before = [(xy, unreal.RenderingLibrary.read_render_target_raw_pixel(world, water_rt, *xy)) for xy in scan]
    volume_before = component.get_water_volume()
    component.step_simulation(.016)
    time.sleep(.2)
    pixels_after = [(xy, unreal.RenderingLibrary.read_render_target_raw_pixel(world, water_rt, *xy)) for xy in scan]
    volume_after = component.get_water_volume()
    print('NINJA_WIND_WATER', 'motors', component.get_editor_property('LastWindMotorCount'),
          'volume', volume_before, volume_after)
    assert component.get_editor_property('LastWindMotorCount') == 1
    assert abs(volume_after - volume_before) < .05
    wet_samples = [(xy, a, b) for (xy, a), (_, b) in zip(pixels_before, pixels_after) if a.r > .5]
    assert wet_samples, 'No wet samples in water render target'
    assert any(b.g > a.g + .01 for _, a, b in wet_samples), wet_samples
    print('NINJA_WATER_WET_SAMPLE', wet_samples[0])
    unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Ninja 0')
    try:
        component.step_simulation(.016)
        assert component.get_editor_property('LastWindMotorCount') == 0
    finally:
        unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Ninja 1')
    print('WIND_NINJA_BRIDGE_VERIFIED')
finally:
    editor.destroy_actors(temporary)
