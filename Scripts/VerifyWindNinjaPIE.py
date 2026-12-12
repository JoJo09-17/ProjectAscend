"""Regression test for a placed, non-AutoActivate motor affecting Ninja in PIE."""
import os
from pathlib import Path
import sys
import time

project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
connected = False


def run(source):
    result = remote.run_command(source, raise_on_failure=True)
    for item in result.get('output', []):
        print(item.get('output', '').strip())


try:
    deadline = time.monotonic() + 15
    nodes = []
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(project))]
        if nodes:
            break
        time.sleep(.1)
    assert len(nodes) == 1, f'Expected one project editor, found {len(nodes)}'
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('''
import unreal
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
point = unreal.Vector(3000, 3000, 140)
motor_actor = editor.spawn_actor_from_class(unreal.AscendWindMotorActor, point)
motor_actor.set_actor_label('__WindNinjaPIEMotor__')
motor = motor_actor.get_editor_property('motor')
motor.set_editor_property('profile', None)
motor.set_editor_property('auto_activate', False)
motor.set_editor_property('bEnabled', True)
motor.set_editor_property('radius', 1000.)
motor.set_editor_property('strength', 5000.)
ninja_actor = editor.spawn_actor_from_class(unreal.FluidNinjaCppActor, point)
ninja_actor.set_actor_label('__WindNinjaPIECanvas__')
ninja = ninja_actor.get_editor_property('ninja_live_component')
ninja.set_editor_property('default_preset_asset', unreal.load_asset('/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default'))
print('WIND_NINJA_PIE_SETUP', motor.is_active(), motor.get_editor_property('bEnabled'))
''')
    run('import unreal; unreal.EditorLevelLibrary.editor_play_simulate()')
    time.sleep(3)
    run('''
import unreal
worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(worlds) == 1
world = worlds[0]
actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
print('WIND_NINJA_PIE_CANDIDATES', [a.get_actor_label() for a in actors if 'WindNinjaPIE' in a.get_actor_label()])
motor_actor = next(a for a in actors if a.get_actor_label() == '__WindNinjaPIEMotor__')
ninja_actor = next(a for a in actors if a.get_actor_label() == '__WindNinjaPIECanvas__')
motor = motor_actor.get_editor_property('motor')
ninja = ninja_actor.get_editor_property('ninja_live_component')
assert not motor.is_active(), 'This test needs a non-AutoActivate motor'
assert ninja.get_editor_property('init_done'), 'Ninja did not initialize in PIE'
ninja.step_simulation(.016)
assert ninja.get_editor_property('LastWindMotorCount') == 1, 'Enabled placed motor was not gathered'
rt = ninja.get_wind_input_render_target()
pixel = unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt,
    rt.get_editor_property('size_x') // 2, rt.get_editor_property('size_y') // 2)
print('WIND_NINJA_PIE_PIXEL', pixel)
assert pixel.r > .1, pixel
motor.set_editor_property('bEnabled', False)
ninja.step_simulation(.016)
assert ninja.get_editor_property('LastWindMotorCount') == 0, 'bEnabled did not stop injection'
rt = ninja.get_editor_property('render_targets_map')['RT_Painter']
pixel = unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt,
    rt.get_editor_property('size_x') // 2, rt.get_editor_property('size_y') // 2)
assert abs(pixel.r) < .01, ('Old wind was left in the persistent painter', pixel)
print('WIND_NINJA_PIE_VERIFIED')
''')
finally:
    try:
        if connected:
            try:
                run('import unreal; unreal.EditorLevelLibrary.editor_end_play()')
            finally:
                run('''
import unreal
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
names = {'__WindNinjaPIEMotor__', '__WindNinjaPIECanvas__'}
actors = [a for a in editor.get_all_level_actors() if a.get_actor_label() in names]
editor.destroy_actors(actors)
print('WIND_NINJA_PIE_CLEANUP', len(actors))
''')
    finally:
        remote.stop()
