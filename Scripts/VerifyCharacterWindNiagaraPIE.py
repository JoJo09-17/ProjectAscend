"""End-to-end continuous motion tests: no notify, speed scaling, freeze, teleport, GPU particles.

Every simulation/configuration change is restricted to PIE; no assets are saved.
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
connected = started_pie = False


def run(source):
    result = remote.run_command(source, raise_on_failure=True)
    output = '\n'.join(item.get('output', '') for item in result.get('output', []))
    print(output.strip(), flush=True)
    return output


try:
    deadline = time.monotonic() + 45
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(project))]
        if nodes:
            break
        time.sleep(.2)
    assert len(nodes) == 1
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('''
import unreal
assert not unreal.EditorLevelLibrary.get_pie_worlds(False)
performance_settings = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
old_background_throttle = performance_settings.get_editor_property('bThrottleCPUWhenNotForeground')
performance_settings.set_editor_property('bThrottleCPUWhenNotForeground', False)
unreal.EditorLevelLibrary.editor_play_simulate()
''')
    started_pie = True
    time.sleep(3)
    run('''
import unreal, math, json
from pathlib import Path
world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
heroes = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)
hero = heroes[0]
for candidate in heroes:
    melee = candidate.get_component_by_class(unreal.AscendMeleeCombatComponent)
    print('MOTION_HERO', candidate.get_name(), melee.get_editor_property('profile').get_name() if melee and melee.get_editor_property('profile') else None)
wind = hero.get_component_by_class(unreal.AscendCharacterWindComponent)
mesh = hero.get_component_by_class(unreal.SkeletalMeshComponent)
hero.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
for other in heroes[1:]:
    other.get_component_by_class(unreal.AscendCharacterWindComponent).set_editor_property('profile', None)
field = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindFieldActor)[0].get_editor_property('field')
fx = next(c for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.NiagaraActor)
          for c in a.get_components_by_class(unreal.NiagaraComponent)
          if c.get_asset() and c.get_asset().get_name() == 'NS_Fountain')
assert field.is_niagara_bound(fx)
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindMotorActor):
    for motor in actor.get_components_by_class(unreal.AscendWindMotorComponent):
        motor.set_editor_property('enabled', False)
sequence = unreal.load_asset('/Game/Combat/Melee/Manny/KatanaV02/Manny_Saber_AS_Combo_Attack_01_01_V02_Seq')
assert sequence
assert not any(isinstance(e.get_editor_property('notify_state_class'), unreal.AscendWindOutputNotifyState)
               for e in unreal.AnimationLibrary.get_animation_notify_events(sequence))
mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
mesh.play_animation(sequence, False)
mesh.set_play_rate(.5)
wind.stop_all_wind()
motion_label = 'half_speed'
motion_frames = {}
motion_counts = set()
motion_windows = set()

def motion_record(dt):
    if not motion_label:
        return
    velocity = wind.get_motion_sample_velocity(6)
    phase = mesh.get_position() / sequence.get_play_length()
    motion_counts.add(wind.get_motion_source_count())
    motion_windows.add(wind.get_active_wind_count())
    if motion_label in ('frozen', 'teleport') or .08 < phase < .85:
        motion_frames.setdefault(motion_label, []).append(velocity.length())

motion_callback = unreal.register_slate_post_tick_callback(motion_record)
print('MOTION_SEQUENCE_LENGTH', sequence.get_play_length())
''')
    # Existing clip is under two seconds; five seconds covers its half-speed run.
    time.sleep(5)
    run("motion_label = 'full_speed'; mesh.play_animation(sequence, False); mesh.set_play_rate(1.0); wind.stop_all_wind()")
    time.sleep(3)
    run('''
assert motion_counts == {1}, motion_counts
assert motion_windows == {0}, motion_windows
half = sum(motion_frames['half_speed']) / len(motion_frames['half_speed'])
full = sum(motion_frames['full_speed']) / len(motion_frames['full_speed'])
ratio = full / half
print('MOTION_SPEED_SCALING', half, full, ratio)
assert half > 60 and 1.6 < ratio < 2.4, (half, full, ratio)
mesh.set_editor_property('pause_anims', True)
motion_label = None
''')
    time.sleep(.2)
    run("motion_label = 'frozen'")
    time.sleep(.3)
    run('''
assert max(motion_frames['frozen']) < .01, motion_frames['frozen']
assert all(not m.get_editor_property('enabled') for m in hero.get_components_by_class(unreal.AscendWindMotorComponent))
print('MOTION_FROZEN_ZERO', len(motion_frames['frozen']))
motion_label = 'teleport'
hero.set_actor_location(hero.get_actor_location() + unreal.Vector(1000, 0, 0), False, True)
''')
    time.sleep(.2)
    run('''
assert motion_frames['teleport'] and max(motion_frames['teleport']) < .01, motion_frames.get('teleport')
print('MOTION_TELEPORT_RESET_OK')
motion_label = None
unreal.unregister_slate_post_tick_callback(motion_callback)
motion_callback = None
old_cvars = {n: unreal.SystemLibrary.get_console_variable_int_value(n)
             for n in ('r.Wind.Enabled', 'r.Wind.Injection', 'r.Wind.Simulation')}
unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Enabled 1')
unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Simulation 1')
unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Injection 0')
center = fx.get_world_location()
hero.set_actor_location(center + unreal.Vector(-40, 0, -10), False, True)
hero.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
field.set_field_center(center)
field.set_editor_property('environment_wind', unreal.Vector(0, 0, 0))
field.set_editor_property('grid_resolution', unreal.IntVector(40, 32, 16))
mesh.set_editor_property('pause_anims', False)
mesh.play_animation(sequence, True)
mesh.set_play_rate(1.0)
fx.reinitialize_system()

def capture_motion_particles(label):
    cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(fx)
    result = unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(
        cache, unreal.NiagaraSimCacheCreateParameters(), fx)
    cache = result[1] if isinstance(result, tuple) else result
    assert cache and cache.get_num_frames() > 0
    velocities = cache.read_vector_attribute('Velocity', 'Fountain')
    positions = cache.read_position_attribute('Position', 'Fountain')
    near = [math.hypot(v.x, v.y) for v, p in zip(velocities, positions)
            if abs(p.x - center.x) < 400 and abs(p.y - center.y) < 400 and abs(p.z - center.z) < 350]
    assert near
    mean = sum(near) / len(near)
    print('MOTION_NIAGARA', label, 'near_particles', len(near), 'horizontal_speed', mean,
          'field_sources', field.get_last_motor_count(), 'notify_windows', wind.get_active_wind_count())
    return mean
''')
    time.sleep(2)
    run("particles_off = capture_motion_particles('injection_off'); unreal.SystemLibrary.execute_console_command(world, 'r.Wind.Injection 1')")
    time.sleep(2)
    run('''
particles_on = capture_motion_particles('motion_injection')
assert wind.get_active_wind_count() == 0
assert particles_on - particles_off > 10, (particles_off, particles_on)
report = {'half_speed_cm_s': half, 'full_speed_cm_s': full, 'play_rate_ratio': ratio,
          'frozen_zero': True, 'teleport_reset': True, 'motion_sources': 1,
          'notify_windows': 0, 'particle_horizontal_speed_off': particles_off,
          'particle_horizontal_speed_on': particles_on}
Path(unreal.Paths.project_saved_dir(), 'CharacterMotionWindVerification.json').write_text(json.dumps(report, indent=2))
print('CHARACTER_MOTION_WIND_NIAGARA_PASS')
''')
finally:
    try:
        if connected and started_pie:
            run('''
if 'motion_callback' in globals() and motion_callback is not None:
    unreal.unregister_slate_post_tick_callback(motion_callback)
if 'old_cvars' in globals():
    for name, value in old_cvars.items():
        unreal.SystemLibrary.execute_console_command(world, f'{name} {value}')
unreal.EditorLevelLibrary.editor_end_play()
performance_settings.set_editor_property('bThrottleCPUWhenNotForeground', old_background_throttle)
''')
    finally:
        remote.stop()

