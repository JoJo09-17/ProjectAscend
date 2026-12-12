"""Check that smoke wind cannot persist in Painter V2's feedback buffer.

Run through RunEditorPython.py. Uses temporary editor actors away from gameplay.
"""
import json
from pathlib import Path
import unreal

pie_worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
world = pie_worlds[0] if pie_worlds else unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors = []
report = []
base = unreal.Vector(90000, 90000, 1800)


def spawn(cls):
    if pie_worlds:
        statics = unreal.get_default_object(unreal.GameplayStatics)
        transform = unreal.Transform(location=base)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        statics.call_method('FinishSpawningActor', args=(
            actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    else:
        actor = editor.spawn_actor_from_class(cls, base)
    assert actor
    actors.append(actor)
    return actor


def pixel(rt):
    return unreal.RenderingLibrary.read_render_target_raw_pixel(
        world, rt, rt.get_editor_property('size_x') // 2, rt.get_editor_property('size_y') // 2)


def step(component):
    # Remove solver history while retaining the painter. Seed smoke density,
    # because Ninja only transports velocity where the previous fluid exists.
    targets = component.get_editor_property('render_targets_map')
    for name in ['RT_Composite', 'RT_Advection', 'RT_PressureDivergence', 'RT_PressureDivergenceTemp']:
        unreal.RenderingLibrary.clear_render_target2d(world, targets[name],
            unreal.LinearColor(0., 0., 1. if name == 'RT_Advection' else 0., 0.))
    component.step_simulation(.016)


try:
    motor = spawn(unreal.AscendWindMotorActor).get_editor_property('motor')
    motor.set_editor_property('profile', None)
    motor.set_editor_property('radius', 4500.)
    motor.set_editor_property('strength', 5000.)
    for preset in ['/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default',
                   '/Game/ArtAsset/VFX/Fluids/Character/DA/DA_Fluid_Character_Wind']:
        for double in [False, True]:
            component = spawn(unreal.FluidNinjaCppActor).get_editor_property('ninja_live_component')
            component.set_editor_property('default_preset_asset', unreal.load_asset(preset))
            component.initialize_simulation()
            assert component.get_editor_property('init_done')
            # Isolate wind from asynchronous Niagara brush input.
            component.set_editor_property('UsePAINTER_V2_ToTrackObjects', True)
            painter_system = component.get_editor_property('NiagaraBasedPainter')
            if painter_system:
                painter_system.deactivate()
                painter_system.set_component_tick_enabled(False)
            component.set_editor_property('EnablePainterDoubleBuffering', double)
            component.set_editor_property('UseRenderTargetAsInput', False)
            component.set_editor_property('WindPainterVelocityScale', .001)
            source = unreal.load_asset(preset)
            isolated = unreal.new_object(unreal.FluidNinjaPresetAsset)
            for name in ('VeloOffsetX VeloOffsetY VeloFromBrushMotion VeloStrength VeloRotate VeloAmpNoise '
                         'InputFeedback FlowFeedback Divergence BrushSize BrushStrength BrushHardness '
                         'DensityTxtMult BrushPuncture VeloDirNoise Speed VeloFromSimAreaMotion '
                         'SimEdgeBouncyness FadeDensityAtSimEdge VeloDirNoiseSize VeloDirNoiseSpeed '
                         'EdgeMaskWidth DensityTxtScale DensityTxtOffsetX DensityTxtOffsetY BrushNoise '
                         'VeloInputTile VeloInputOffsetSpeed DensityInputNoiseAmp DensityInputNoiseOffset '
                         'DensityInputNoiseTile BrushRnd OffsetFromSimAreaMotion EraserMode MetaData '
                         'DensityTexture VelocityTexture').split():
                isolated.set_editor_property(name, source.get_editor_property(name))
            isolated.set_editor_property('AdditionalValues', source.get_preset_values())
            for name in ['VeloAmpNoise', 'VeloDirNoise', 'VeloOffsetX', 'VeloOffsetY', 'FlowFeedback', 'BrushPuncture', 'Divergence']:
                isolated.set_editor_property(name, 0.)
                values = dict(isolated.get_editor_property('AdditionalValues'))
                values[name] = '0'
                isolated.set_editor_property('AdditionalValues', values)
            isolated.set_editor_property('VelocityTexture', None)
            values = dict(isolated.get_editor_property('AdditionalValues'))
            values['VelocityTemplate'] = ''
            isolated.set_editor_property('AdditionalValues', values)
            component.load_preset_asset(isolated)
            component.set_additional_fluidsim_params()
            component.reset_simulation()
            painter = component.get_editor_property('render_targets_map')['RT_Painter']
            unreal.RenderingLibrary.clear_render_target2d(world, painter, unreal.LinearColor(0., 0., 1., 1.))
            motor.set_editor_property('bEnabled', True)
            step(component)
            assert component.get_editor_property('LastWindMotorCount') == 1
            scratch = component.get_wind_input_render_target()
            fresh = pixel(scratch)
            persistent = pixel(painter)
            active_output = pixel(component.get_velocity_render_target())
            assert fresh.r > .01, fresh
            assert abs(persistent.r) < .001 and abs(persistent.g) < .001, persistent
            assert abs(fresh.b - persistent.b) < .001 and abs(fresh.a - persistent.a) < .001
            for _ in range(30):
                step(component)
            sustained = pixel(scratch)
            sustained_output = pixel(component.get_velocity_render_target())
            assert abs(sustained.r - fresh.r) < .001, ('Wind accumulated between steps', fresh, sustained)
            motor.set_editor_property('bEnabled', False)
            step(component)
            stopped = pixel(component.get_velocity_render_target())
            assert component.get_editor_property('LastWindMotorCount') == 0
            assert abs(pixel(painter).r) < .001
            assert abs(sustained_output.r - stopped.r) > .001, ('Public solver did not consume fresh wind', sustained_output, stopped)
            for _ in range(30):
                step(component)
            after = pixel(component.get_velocity_render_target())
            assert abs(after.r - stopped.r) < .001, ('Stopped wind was replayed', stopped, after)
            record = dict(preset=preset, double_buffer=double, fresh_input=fresh.r,
                          sustained_input=sustained.r, active_velocity=active_output.r,
                          stopped_velocity=stopped.r, after_half_second=after.r)
            report.append(record)
            print('NINJA_WIND_RETENTION_CASE', record)
    (Path(unreal.Paths.project_saved_dir()) / 'NinjaWindRetentionVerification.json').write_text(
        json.dumps(report, indent=2), encoding='utf-8')
    print('NINJA_WIND_RETENTION_PASS')
finally:
    if pie_worlds:
        for actor in actors:
            actor.destroy_actor()
    else:
        editor.destroy_actors(actors)
