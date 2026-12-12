"""GPU particle readback: verify Fountain responds to opposite wind directions in PIE.

Runs transient PIE-only changes. No asset or level is saved.
Pass --pid when more than one editor is open.
"""
import argparse
import json
import os
from pathlib import Path
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument('--pid', type=int)
parser.add_argument('--authored-only', action='store_true', help='Compare the placed motor settings against injection disabled')
args = parser.parse_args()
project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
started_pie = False
node_id = None


def run(source):
    for attempt in range(3):
        try:
            result = remote.run_command(source, raise_on_failure=True)
            break
        except OSError:
            if attempt == 2 or not node_id:
                raise
            remote.close_command_connection()
            time.sleep(.5)
            remote.open_command_connection(node_id)
    for item in result.get('output', []):
        print(item.get('output', '').strip(), flush=True)
    return result


try:
    time.sleep(2)
    nodes = [n for n in remote.remote_nodes
             if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(project))]
    if args.pid:
        for node in nodes:
            remote.open_command_connection(node['node_id'])
            result = remote.run_command('import os; print(os.getpid())', raise_on_failure=True)
            if any(item.get('output', '').strip() == str(args.pid) for item in result.get('output', [])):
                node_id = node['node_id']
                break
            remote.close_command_connection()
        else:
            raise RuntimeError(f'Editor PID {args.pid} not found')
    else:
        assert len(nodes) == 1, f'Expected one editor, found {len(nodes)}; use --pid'
        remote.open_command_connection(nodes[0]['node_id'])
        node_id = nodes[0]['node_id']

    run('import unreal; assert not unreal.EditorLevelLibrary.get_pie_worlds(False), "Stop the existing PIE session before this test"')
    run('unreal.EditorLevelLibrary.editor_play_simulate()')
    started_pie = True
    time.sleep(3)
    run('''
import unreal, json
from pathlib import Path
wind_test_world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
wind_test_field = unreal.GameplayStatics.get_all_actors_of_class(wind_test_world, unreal.AscendWindFieldActor)[0].get_editor_property('field')
wind_test_fx = next(c for a in unreal.GameplayStatics.get_all_actors_of_class(wind_test_world, unreal.NiagaraActor)
                    for c in a.get_components_by_class(unreal.NiagaraComponent)
                    if c.get_asset() and c.get_asset().get_path_name() == '/Game/ArtAsset/VFX/Niagara/NS_Fountain.NS_Fountain')
assert wind_test_field.is_niagara_bound(wind_test_fx)
wind_test_motors = [c for a in unreal.GameplayStatics.get_all_actors_of_class(wind_test_world, unreal.AscendWindMotorActor)
                    for c in a.get_components_by_class(unreal.AscendWindMotorComponent)]
assert wind_test_motors
wind_test_cvars = {n: unreal.SystemLibrary.get_console_variable_int_value(n)
                   for n in ('r.Wind.Enabled', 'r.Wind.Injection', 'r.Wind.Simulation')}
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Enabled 1')
wind_test_field.set_field_center(wind_test_fx.get_world_location())
wind_test_results = {}

def wind_test_capture(label):
    cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(wind_test_fx)
    captured = unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(
        cache, unreal.NiagaraSimCacheCreateParameters(), wind_test_fx)
    cache = captured[1] if isinstance(captured, tuple) else captured
    assert cache and cache.get_num_frames() > 0, 'GPU readback failed'
    velocities = cache.read_vector_attribute('Velocity', 'Fountain')
    positions = cache.read_position_attribute('Position', 'Fountain')
    assert velocities, 'No GPU particle velocities captured'
    origin = wind_test_fx.get_world_location()
    result = {
        'particles': len(velocities),
        'mean_vx': sum(v.x for v in velocities) / len(velocities),
        'mean_vy': sum(v.y for v in velocities) / len(velocities),
        'mean_vz': sum(v.z for v in velocities) / len(velocities),
        'mean_offset_x': sum(p.x - origin.x for p in positions) / len(positions),
        'motors': wind_test_field.get_last_motor_count(),
    }
    wind_test_results[label] = result
    print('WIND_GPU_RESPONSE', label, json.dumps(result))
    Path(unreal.Paths.project_saved_dir(), 'FountainWindResponse.json').write_text(json.dumps(wind_test_results, indent=2))
''')
    if args.authored_only:
        run("print('AUTHORED_MOTOR_AXIS', wind_test_motors[0].get_forward_vector())")
        for label, enabled, resolution in [('authored_off', 0, 40), ('authored_on', 1, 32)]:
            run(f'''
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Injection {enabled}')
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Simulation 1')
wind_test_field.set_editor_property('environment_wind', unreal.Vector(0, 0, 0))
wind_test_field.set_editor_property('grid_resolution', unreal.IntVector({resolution}, 32, 16))
wind_test_fx.reinitialize_system()
''')
            time.sleep(6)
            run(f"wind_test_capture('{label}')")
        run('''
off, on = wind_test_results['authored_off'], wind_test_results['authored_on']
axis = wind_test_motors[0].get_forward_vector()
response = sum((on['mean_v' + k] - off['mean_v' + k]) * getattr(axis, k) for k in 'xyz')
print('AUTHORED_WIND_RESPONSE_CM_S', response)
assert response > 10, response
''')
        sys.exit(0)
    for label, sign, resolution in [('volume_positive', 1, 40), ('volume_negative', -1, 32)]:
        run(f'''
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Injection 0')
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Simulation 0')
wind_test_field.set_editor_property('environment_wind', unreal.Vector({sign * 1000}, 0, 0))
wind_test_field.set_editor_property('grid_resolution', unreal.IntVector({resolution}, 32, 16))
wind_test_fx.reinitialize_system()
''')
        time.sleep(4)
        run(f"wind_test_capture('{label}')")

    for label, yaw, resolution in [('motor_positive', 0, 40), ('motor_negative', 180, 32)]:
        run(f'''
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Injection 1')
unreal.SystemLibrary.execute_console_command(wind_test_world, 'r.Wind.Simulation 1')
wind_test_field.set_editor_property('environment_wind', unreal.Vector(0, 0, 0))
wind_test_field.set_editor_property('grid_resolution', unreal.IntVector({resolution}, 32, 16))
for motor in wind_test_motors:
    motor.set_editor_property('enabled', False)
motor = wind_test_motors[0]
motor.set_editor_property('profile', None)
motor.set_editor_property('motor_type', unreal.AscendWindMotorType.DIRECTIONAL)
motor.set_editor_property('shape', unreal.AscendWindMotorShape.SPHERE)
motor.set_editor_property('radius', 1400.0)
motor.set_editor_property('strength', 1500.0)
motor.set_editor_property('strength_scale', 1.0)
motor.set_editor_property('enabled', True)
motor.get_owner().set_actor_location(wind_test_fx.get_world_location(), False, False)
motor.get_owner().set_actor_rotation(unreal.Rotator(pitch=0, yaw={yaw}, roll=0), False)
wind_test_fx.reinitialize_system()
''')
        time.sleep(4)
        run(f"wind_test_capture('{label}')")
    run('''
for prefix in ('volume', 'motor'):
    positive = wind_test_results[prefix + '_positive']['mean_vx']
    negative = wind_test_results[prefix + '_negative']['mean_vx']
    assert positive > 100 and negative < -100, (prefix, positive, negative)
print('FOUNTAIN_WIND_RESPONSE_PASS')
''')
finally:
    try:
        if started_pie:
            run('''
if 'wind_test_cvars' in globals():
    for name, value in wind_test_cvars.items():
        unreal.SystemLibrary.execute_console_command(wind_test_world, f'{name} {value}')
unreal.EditorLevelLibrary.editor_end_play()
''')
    finally:
        remote.stop()
