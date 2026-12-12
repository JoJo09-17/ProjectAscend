"""Compare raw and smoothed hand velocity on the same real attack clip in PIE.

Uses isolated temporary actors/profiles; never saves a level or edits gameplay actors.
"""
from pathlib import Path
import os
import sys
import time

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
connected = False

def run(code):
    result = remote.run_command(code, raise_on_failure=True)
    for line in result.get('output', []):
        print(line.get('output', '').rstrip(), flush=True)

try:
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(root))]
        if len(nodes) == 1:
            break
        time.sleep(.2)
    assert len(nodes) == 1
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('''
import unreal, json, math
from pathlib import Path
wt_actors = []
wt_callback = None
wt_started = False
wt_perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
wt_throttle = wt_perf.get_editor_property('bThrottleCPUWhenNotForeground')
wt_perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
if not unreal.EditorLevelLibrary.get_pie_worlds(False):
    unreal.EditorLevelLibrary.editor_play_simulate()
    wt_started = True
''')
    time.sleep(3)
    run('''
wt_world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
wt_clip = unreal.load_asset('/Game/Combat/Melee/Manny/KatanaV02/Manny_Saber_AS_Combo_Attack_01_01_V02_Seq')
assert wt_clip
wt_class = unreal.load_asset('/Game/Blueprints/AI/BP_Saber').generated_class()
wt_statics = unreal.get_default_object(unreal.GameplayStatics)
wt_rows = []
for index, label in enumerate(('raw', 'smoothed')):
    transform = unreal.Transform(location=unreal.Vector(30000 + index * 1000, 30000, 400))
    actor = wt_statics.call_method('BeginDeferredActorSpawnFromClass', args=(wt_world, wt_class, transform,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    assert actor
    wt_actors.append(actor)
    actor.set_editor_property('auto_possess_player', unreal.AutoReceiveInput.DISABLED)
    actor.set_editor_property('auto_possess_ai', unreal.AutoPossessAI.DISABLED)
    actor.set_actor_enable_collision(False)
    wt_statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    actor.set_actor_tick_enabled(False)
    actor.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
    mesh.set_editor_property('enable_update_rate_optimizations', False)
    component = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
    profile = unreal.new_object(unreal.AscendCharacterWindProfile, outer=actor)
    source = unreal.AscendWindMotionSource()
    source.set_editor_property('bone', 'hand_r')
    profile.set_editor_property('motion_sources', [source])
    profile.set_editor_property('default_motor', unreal.load_asset('/Game/Combat/Wind/DA_CharacterMotionResponse'))
    profile.set_editor_property('combat_only', False)
    profile.set_editor_property('minimum_speed', 60.0)
    profile.set_editor_property('minimum_speed_blend_range', 0.0 if label == 'raw' else 60.0)
    profile.set_editor_property('velocity_smoothing_rate', 0.0 if label == 'raw' else 8.0)
    profile.set_editor_property('velocity_release_rate', 6000.0 if label == 'raw' else 6.0)
    component.set_editor_property('profile', profile)
    mesh.play_animation(wt_clip, True)
    component.stop_all_wind()
    wt_rows.append({'label': label, 'mesh': mesh, 'component': component, 'profile': profile, 'samples': []})
wt_phase = 'playing'
def wt_record(dt):
    t = unreal.GameplayStatics.get_time_seconds(wt_world)
    for row in wt_rows:
        v = row['component'].get_motion_sample_velocity(0)
        row['samples'].append((t, v.x, v.y, v.z, wt_phase))
wt_callback = unreal.register_slate_post_tick_callback(wt_record)
''')
    time.sleep(4)
    run('''
wt_phase = 'stopped'
for row in wt_rows:
    row['mesh'].set_editor_property('pause_anims', True)
''')
    time.sleep(1.5)
    run('''
unreal.unregister_slate_post_tick_callback(wt_callback)
wt_callback = None
wt_report = {'clip': wt_clip.get_path_name(), 'results': {}}
for row in wt_rows:
    playing = [s for s in row['samples'] if s[4] == 'playing']
    stopped = [s for s in row['samples'] if s[4] == 'stopped']
    accelerations = []
    for a, b in zip(playing[2:], playing[3:]):
        dt = b[0] - a[0]
        if .001 < dt < .1:
            accelerations.append(math.sqrt(sum((b[i]-a[i])**2 for i in (1,2,3))) / dt)
    assert len(accelerations) >= 20, (row['label'], len(accelerations))
    assert max(math.sqrt(sum(s[i]**2 for i in (1,2,3))) for s in playing) > 100
    final_speed = math.sqrt(sum(stopped[-1][i]**2 for i in (1,2,3)))
    assert final_speed < 5, (row['label'], final_speed)
    wt_report['results'][row['label']] = {'samples': len(playing), 'mean_acceleration': sum(accelerations)/len(accelerations),
        'peak_acceleration': max(accelerations), 'settled_speed': final_speed}
ratio = wt_report['results']['smoothed']['mean_acceleration'] / wt_report['results']['raw']['mean_acceleration']
wt_report['mean_acceleration_ratio'] = ratio
Path(unreal.Paths.project_saved_dir(), 'CharacterWindTransitionsPIE.json').write_text(json.dumps(wt_report, indent=2))
assert ratio < .85, wt_report
print('CHARACTER_WIND_TRANSITIONS_PIE_PASS', json.dumps(wt_report))
''')
finally:
    try:
        if connected:
            run('''
if globals().get('wt_callback') is not None:
    unreal.unregister_slate_post_tick_callback(wt_callback)
    wt_callback = None
for actor in globals().get('wt_actors', []):
    if unreal.SystemLibrary.is_valid(actor): actor.destroy_actor()
if globals().get('wt_started', False): unreal.EditorLevelLibrary.editor_end_play()
if 'wt_perf' in globals(): wt_perf.set_editor_property('bThrottleCPUWhenNotForeground', wt_throttle)
print('WIND_TRANSITION_QA_CLEANED_UP')
''')
    finally:
        remote.stop()
