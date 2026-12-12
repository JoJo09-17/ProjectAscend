"""Check runtime motion sources on every configured Blueprint in transient PIE actors.

An existing PIE session stays running. Test actors spawn far from gameplay,
cannot possess a controller or collide, and are removed in finally.
"""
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


def run(code):
    result = remote.run_command(code, raise_on_failure=True)
    print('\n'.join(item.get('output', '') for item in result.get('output', [])).strip(), flush=True)


try:
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(project))]
        if nodes:
            break
        time.sleep(.1)
    assert len(nodes) == 1
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('''
import unreal, json
from pathlib import Path
all_wind_qa_actors = []
all_wind_qa_callback = None
all_wind_qa_started_pie = False
all_wind_qa_perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
all_wind_qa_throttle = all_wind_qa_perf.get_editor_property('bThrottleCPUWhenNotForeground')
all_wind_qa_perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
if not unreal.EditorLevelLibrary.get_pie_worlds(False):
    unreal.EditorLevelLibrary.editor_play_simulate()
    all_wind_qa_started_pie = True
''')
    time.sleep(2)
    run('''
all_wind_qa_world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
all_wind_qa_rows = json.loads(Path(unreal.Paths.project_saved_dir(), 'AllCharacterWindAssets.json').read_text())
for index, row in enumerate(all_wind_qa_rows):
    if row.get('excluded'):
        for dummy in unreal.GameplayStatics.get_all_actors_of_class(all_wind_qa_world, unreal.AscendDummyEnemy):
            component = dummy.get_component_by_class(unreal.AscendCharacterWindComponent)
            assert component.get_editor_property('profile') is None and component.get_motion_source_count() == 0
        continue
    cls = unreal.load_asset(row['blueprint']).generated_class()
    transform = unreal.Transform(location=unreal.Vector(30000 + index * 1000, 30000, 400))
    # Internal Blueprint spawning functions have no Python glue; invoke their
    # reflected UFunctions so construction runs in the requested PIE world.
    statics = unreal.get_default_object(unreal.GameplayStatics)
    actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
        all_wind_qa_world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
        None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    assert actor
    all_wind_qa_actors.append((actor, row))
    actor.set_editor_property('auto_possess_player', unreal.AutoReceiveInput.DISABLED)
    actor.set_editor_property('auto_possess_ai', unreal.AutoPossessAI.DISABLED)
    actor.set_actor_enable_collision(False)
    statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    actor.set_actor_tick_enabled(False)
    actor.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
''')
    time.sleep(.5)
    run('''
all_wind_qa_samples = {row['blueprint']: [] for actor, row in all_wind_qa_actors}
for actor, row in all_wind_qa_actors:
    actor.get_component_by_class(unreal.SkeletalMeshComponent).set_editor_property('pause_anims', True)
    component = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
    assert component.get_motion_source_count() == row['sources'], (row, component.get_motion_source_count())

def all_wind_qa_move(dt):
    step = unreal.GameplayStatics.get_world_delta_seconds(all_wind_qa_world)
    for actor, row in all_wind_qa_actors:
        component = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
        velocities = [component.get_motion_sample_velocity(i).length() for i in range(row['sources'])]
        all_wind_qa_samples[row['blueprint']].append(max(velocities))
        actor.set_actor_location(actor.get_actor_location() + unreal.Vector(250 * step, 0, 0), False, False)

all_wind_qa_callback = unreal.register_slate_post_tick_callback(all_wind_qa_move)
''')
    time.sleep(1.5)
    run('''
all_wind_qa_report = []
for actor, row in all_wind_qa_actors:
    samples = all_wind_qa_samples[row['blueprint']][2:]
    assert samples and max(samples) > 100, (row['blueprint'], samples)
    component = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
    assert component.get_motion_source_count() == row['sources']
    assert component.get_active_wind_count() == 0, row['blueprint']
    result = dict(row, peak_speed_cm_s=max(samples))
    all_wind_qa_report.append(result)
    print('ALL_CHARACTER_MOTION_RUNTIME_OK', actor.get_class().get_name(), row['sources'], round(max(samples), 1))
assert len(all_wind_qa_report) == 16
Path(unreal.Paths.project_saved_dir(), 'AllCharacterWindPIE.json').write_text(json.dumps(all_wind_qa_report, indent=2))
print('ALL_CHARACTER_WIND_PIE_PASS', len(all_wind_qa_report))
''')
finally:
    try:
        if connected:
            run('''
if 'all_wind_qa_callback' in globals() and all_wind_qa_callback is not None:
    unreal.unregister_slate_post_tick_callback(all_wind_qa_callback)
    all_wind_qa_callback = None
for actor, row in globals().get('all_wind_qa_actors', []):
    if unreal.SystemLibrary.is_valid(actor):
        actor.destroy_actor()
if globals().get('all_wind_qa_started_pie', False):
    unreal.EditorLevelLibrary.editor_end_play()
if 'all_wind_qa_perf' in globals():
    all_wind_qa_perf.set_editor_property('bThrottleCPUWhenNotForeground', all_wind_qa_throttle)
print('ALL_CHARACTER_WIND_QA_CLEANUP')
''')
    finally:
        remote.stop()
