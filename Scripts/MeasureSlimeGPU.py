"""Reproducible CPU/GPU full-frame comparison in an isolated temporary PIE fixture.

Run only when no PIE/trace is active:
    python Scripts/RunEditorPython.py Scripts/MeasureSlimeGPU.py

This file does not import/execute another verification script. It starts one PIE,
runs CPU 1/2/4 then GPU 1/2/4 using the same authored BP/profile, and ends PIE.
Every trial gets fresh actors. Each body's actual AI chases its own hidden,
player-controlled pawn 900 cm ahead in a separate lane. No manual launch, damage,
profile alteration, screenshot/export, or blocking GPU readback is used.

Timings are whole PIE/editor frames, including Python sampling and tracing. They
are NOT isolated GPU-kernel timings. Use the named trace regions and actual
GameThread/GPU timelines to attribute the difference to Slime scopes.
"""
import datetime
import json
import math
import time
import traceback
from pathlib import Path

import unreal


def vector(value):
    return [float(value.x), float(value.y), float(value.z)]


def valid(value):
    return value is not None and unreal.SystemLibrary.is_valid(value)


def summary(values):
    ordered = sorted(values)

    def quantile(fraction):
        index = (len(ordered) - 1) * fraction
        lower = math.floor(index)
        upper = math.ceil(index)
        return ordered[lower] + (ordered[upper] - ordered[lower]) * (index - lower)

    assert ordered
    return {'frames': len(ordered), 'mean_ms': sum(ordered) / len(ordered),
            'p50_ms': quantile(.50), 'p95_ms': quantile(.95),
            'p99_ms': quantile(.99), 'max_ms': ordered[-1]}


def backend(sim):
    data = json.loads(sim.get_gpu_statistics())
    for name in ('active', 'cpu_solver_steps', 'gpu_solver_steps', 'particles',
                 'completed_revision', 'vertex_count', 'overflow_flags', 'fallback_reason'):
        assert name in data, 'Missing backend diagnostic: ' + name
    return data


class SlimeGPUComparison:
    CASES = ((False, 1), (False, 2), (False, 4), (True, 1), (True, 2), (True, 4))
    MIN_FRAMES = 180
    MIN_GAME_SECONDS = 8.
    WARM_GAME_SECONDS = 3.
    WARM_FRAMES = 45
    LANE_GAP = 4500.
    TARGET_LEAD = 900.
    CHANNELS = 'cpu,frame,gpu,bookmark,log'
    # Default 1 omits RDG pass names, so a gpu channel alone cannot attribute
    # SlimeGPU.Solver/Reconstruction/Surface passes. Restore the original value.
    RDG_EVENTS = 3

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE first.'
        self.trace = getattr(unreal, 'TraceUtilLibrary', None)
        assert self.trace, 'The engine-default TraceUtilities plugin must be loaded.'
        assert not self.trace.is_tracing(), 'An existing trace is active; finish it before the comparison.'
        self.initial_channels = set(self.trace.get_enabled_channels())
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.world = None
        self.owns_trace = False
        self.region_open = False
        self.callback = None
        self.case_actors = []
        self.records = []
        self.case_index = 0
        self.cvars = {}
        self.phase = 'startup'
        self.deadline = time.monotonic() + 1200.
        self.phase_deadline = time.monotonic() + 50.
        self.last_wall = time.perf_counter()
        self.last_world_time = None
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeGPUComparison.json').resolve()
        self.run_id = datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
        self.trace_dir = Path(unreal.Paths.project_saved_dir(), 'Profiling', 'SlimeGPUComparison', self.run_id).resolve()
        self.trace_dir.mkdir(parents=True, exist_ok=False)
        self.report = {
            'status': 'running', 'run_id': self.run_id, 'cases': [], 'asset_mutations': False,
            'metric_scope': 'Whole PIE/editor frame delta including sampling, gameplay, CPU/render work, tracing, and synchronization; not isolated GPU-kernel duration.',
            'percentile_method': 'Linear interpolation of sorted frame milliseconds at (N-1)*quantile.',
            'sampling_clocks': {'slate_ms': 'Editor Slate callback delta; engine may clamp long frames.',
                'game_ms': 'Gameplay world delta; engine may clamp or skip non-game frames.',
                'wall_ms': 'High-resolution perf_counter interval between Slate callbacks; includes non-game callbacks.',
                'primary_frame_attribution': 'Use actual GameThread Frame intervals from the named trace region for unclamped complete-frame statistics.'},
            'order': ['cpu_1', 'cpu_2', 'cpu_4', 'gpu_1', 'gpu_2', 'gpu_4'],
            'minimum_frames': self.MIN_FRAMES, 'minimum_game_seconds': self.MIN_GAME_SECONDS,
            'warmup': {'minimum_game_seconds': self.WARM_GAME_SECONDS, 'minimum_frames': self.WARM_FRAMES},
            'fixture': 'Authored BP_Slime/profile; isolated 4500 cm lanes; real sight/AI native hops; hidden player-controlled targets held 900 cm ahead; identical fixed orthographic view of all four lanes.',
            'no_screenshots_or_asset_loads_during_measurement': True,
            'gpu_pass_instrumentation': {'rdg_events': self.RDG_EVENTS,
                'source': 'Engine/Source/Runtime/RenderCore/Private/RenderGraphPrivate.cpp: r.RDG.Events 3 includes pass names.',
                'interpretation': 'Full GPU pass instrumentation adds overhead. Compare only trials with matching instrumentation; preserve the default-event baseline separately.'},
            'trace': {'directory': str(self.trace_dir), 'channels': self.CHANNELS,
                      'console_contract_source': 'Engine/Source/Runtime/Core/Private/ProfilingDebugging/TraceAuxiliary.cpp: Trace.File [Path] [ChannelSet], Trace.Stop, Trace.RegionBegin/End, Trace.Bookmark',
                      'verification_api_source': 'Engine/Plugins/TraceUtilities/Source/TraceUtilities/Public/TraceUtilLibrary.h',
                      'attribution': 'Select SlimeAB_* region; filter real GameThread by ThreadName/ID before summing SlimeSimulation or SlimeGPU_Gameplay. GPU SlimeGPU.* RDG events belong to GPU timeline. Do not sum inclusive nested scopes or mix GPU default export rows into GameThread.'}}
        self.write()
        self.callback = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def now(self):
        return unreal.GameplayStatics.get_time_seconds(self.world)

    def console(self, command):
        unreal.SystemLibrary.execute_console_command(self.world, command)

    def write(self):
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def transition(self, phase, timeout=90.):
        self.phase = phase
        self.phase_deadline = time.monotonic() + timeout
        self.report['phase'] = phase
        self.write()  # Called outside every timed sampling interval.

    def spawn(self, cls, location, rotation=None, scale=None, use_gpu=None):
        transform = unreal.Transform(location=location, rotation=rotation or unreal.Rotator(),
                                     scale=scale or unreal.Vector(1, 1, 1))
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, 'Could not spawn ' + str(cls)
        if use_gpu is not None:
            sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
            assert sim
            sim.set_editor_property('use_gpu', use_gpu)
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        return actor

    def startup(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        if not self.hero:
            return
        self.origin = unreal.Vector(100000, 100000, 10000)
        self.hero.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
        self.hero.set_actor_location(self.origin + unreal.Vector(0, -20000, 300), False, True)
        self.pc.set_actor_tick_enabled(False)
        self.pc.set_ignore_move_input(True)
        self.pc.set_ignore_look_input(True)
        self.hero.disable_input(self.pc)
        # Existing encounter costs must not vary as its enemies acquire/kill the
        # real pawn. Changes affect this PIE world only and vanish when it ends.
        removed = []
        enemy_class = unreal.load_class(None, '/Script/ProjectAscend.AscendEnemyCharacter')
        for actor in unreal.GameplayStatics.get_all_actors_of_class(self.world, enemy_class):
            removed.append(actor.get_path_name())
            controller = actor.get_controller()
            actor.destroy_actor()
            if valid(controller):
                controller.destroy_actor()
        spawner_class = unreal.load_class(None, '/Script/ProjectAscend.AscendMonsterSpawner')
        if spawner_class:
            for actor in unreal.GameplayStatics.get_all_actors_of_class(self.world, spawner_class):
                actor.set_actor_tick_enabled(False)
                actor.destroy_actor()
        self.report['removed_original_pie_enemies'] = removed
        self.report['background'] = 'Original PIE enemies/spawners removed; original environment and editor remain and contribute to whole-frame timings.'
        self.cls = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
        assert self.cls, 'Missing authored BP_Slime.'
        cube = unreal.load_asset('/Engine/BasicShapes/Cube')
        assert cube
        self.floor = self.spawn(unreal.StaticMeshActor, self.origin + unreal.Vector(15000, 6750, -50),
                                scale=unreal.Vector(600, 180, 1))
        mesh = self.floor.get_component_by_class(unreal.StaticMeshComponent)
        mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert mesh.set_static_mesh(cube)
        mesh.set_collision_profile_name('BlockAll')
        self.spawn(unreal.DirectionalLight, self.origin + unreal.Vector(0, 6750, 1000),
                   unreal.Rotator(pitch=-60, yaw=-25, roll=0))
        self.spawn(unreal.SkyLight, self.origin + unreal.Vector(0, 6750, 800))
        self.camera = self.spawn(unreal.CameraActor, self.origin + unreal.Vector(-10000, 6750, 18000),
                                 unreal.Rotator(pitch=-60, yaw=0, roll=0))
        camera_component = self.camera.get_component_by_class(unreal.CameraComponent)
        camera_component.set_editor_property('projection_mode', unreal.CameraProjectionMode.ORTHOGRAPHIC)
        camera_component.set_editor_property('ortho_width', 18000.)
        self.pc.set_view_target_with_blend(self.camera, 0.)
        self.report['viewport_size'] = list(self.pc.get_viewport_size())
        self.report['camera'] = {'projection': 'orthographic', 'width_cm': 18000., 'pitch': -60., 'yaw': 0.,
                                 'follows_average_actor_x_only': True, 'y_offset_cm': 6750.}
        for key, value in (('r.VSync', 0), ('t.MaxFPS', 0), ('ascend.Slime.GPU', 1), ('r.RDG.Events', self.RDG_EVENTS)):
            self.cvars[key] = unreal.SystemLibrary.get_console_variable_float_value(key)
            self.console('%s %s' % (key, value))
        self.report['cvars_before'] = self.cvars.copy()
        self.report['cvars_during'] = {'r.VSync': 0, 't.MaxFPS': 0, 'ascend.Slime.GPU': 1, 'r.RDG.Events': self.RDG_EVENTS}
        self.begin_case()

    def begin_case(self):
        use_gpu, count = self.CASES[self.case_index]
        self.records = []
        self.case_actors = []
        label = ('gpu' if use_gpu else 'cpu') + '_' + str(count)
        self.current = {'name': label, 'use_gpu': use_gpu, 'actor_count': count,
                        'passed': False, 'frames': [], 'hop_evidence': [], 'backend_before': [], 'backend_after': []}
        self.report['cases'].append(self.current)
        for index in range(count):
            home = self.origin + unreal.Vector(0, index * self.LANE_GAP, 46.)
            target = self.spawn(unreal.DefaultPawn, home + unreal.Vector(self.TARGET_LEAD, 0, 35))
            target.set_actor_hidden_in_game(True)
            target.set_actor_enable_collision(False)
            movement = target.get_component_by_class(unreal.PawnMovementComponent)
            if movement:
                movement.set_component_tick_enabled(False)
            target_controller = self.spawn(unreal.PlayerController, home + unreal.Vector(self.TARGET_LEAD, 0, 35))
            target_controller.possess(target)
            target_controller.set_actor_tick_enabled(False)
            assert target.is_player_controlled(), 'AI target was not possessed by a player controller.'
            actor = self.spawn(self.cls, home, unreal.Rotator(pitch=0, yaw=0, roll=0), use_gpu=use_gpu)
            assert actor.get_actor_up_vector().z > .99
            sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
            data = backend(sim)
            assert bool(data['active']) == use_gpu, 'Requested backend did not activate: ' + repr(data)
            profile = actor.get_slime_profile()
            record = {'actor': actor, 'sim': sim, 'target': target, 'controller': target_controller,
                      'path': actor.get_path_name(), 'profile': profile.get_path_name(), 'initial': data,
                      'initial_location': vector(home), 'was_airborne': False, 'total_hops': 0,
                      'measured_hops': 0, 'measured_airborne_frames': 0, 'windup_seen': False}
            self.records.append(record)
            self.case_actors.extend((actor, actor.get_controller(), target, target_controller))
        self.current['spawn_locations'] = [record['initial_location'] for record in self.records]
        self.current['profiles'] = [record['profile'] for record in self.records]
        self.warm_started = self.now()
        self.warm_frames = 0
        self.last_world_time = self.now()
        self.transition('warmup', 120.)

    def drive_and_observe(self, measuring):
        x_total = 0.
        for record in self.records:
            actor = record['actor']
            assert valid(actor) and not actor.is_dead(), 'Fixture actor disappeared, fused, or died.'
            location = actor.get_actor_location()
            assert location.z > self.origin.z - 100., 'Slime left the temporary floor.'
            record['target'].set_actor_location(unreal.Vector(location.x + self.TARGET_LEAD, location.y,
                                                              self.origin.z + 80), False, True)
            airborne = bool(actor.is_slime_hop_airborne())
            if airborne and not record['was_airborne']:
                record['total_hops'] += 1
                if measuring:
                    record['measured_hops'] += 1
            record['was_airborne'] = airborne
            record['windup_seen'] |= bool(actor.is_slime_hop_winding_up())
            if measuring:
                record['measured_airborne_frames'] += int(airborne)
            x_total += location.x
        mean_x = x_total / len(self.records)
        self.camera.set_actor_location(unreal.Vector(mean_x - 10000., self.origin.y + 6750., self.origin.z + 18000.), False, True)

    def begin_trace(self):
        assert not self.trace.is_tracing(), 'Another trace began during the comparison.'
        self.trace_path = self.trace_dir / (self.current['name'] + '.utrace')
        self.region = 'SlimeAB_' + self.current['name']
        # ProcessUserConsoleInput retains quoted path tokens for Trace.File on
        # this engine. Use its reflected native equivalent, which passes an
        # absolute path directly into the same FTraceAuxiliary::Start API.
        accepted = self.trace.start_trace_to_file(self.trace_path.as_posix(), self.CHANNELS.split(','))
        self.owns_trace = True
        self.current['trace_file'] = str(self.trace_path)
        self.current['trace_start_api'] = 'TraceUtilLibrary.start_trace_to_file'
        self.current['trace_start_accepted'] = bool(accepted)
        self.current['equivalent_unquoted_console_command'] = 'Trace.File %s %s' % (self.trace_path.as_posix(), self.CHANNELS)
        self.current['trace_region'] = self.region
        assert accepted, 'Native trace request was rejected for absolute path: ' + str(self.trace_path)
        self.trace_connect_requested = time.monotonic()
        self.transition('trace_connect', 15.)

    def trace_connected(self):
        if not self.trace.is_tracing():
            assert time.monotonic() - self.trace_connect_requested < 10., 'Trace connection did not become ready: ' + str(self.trace_path)
            return
        self.current['trace_connect_wait_seconds'] = time.monotonic() - self.trace_connect_requested
        # Trace startup/channel setup and any buffered tail remain outside the
        # measurement region and outside frame percentiles.
        self.trace_ready_at = self.now() + 1.
        self.transition('trace_settle', 30.)

    def begin_measurement(self):
        self.current['backend_before'] = [backend(record['sim']) for record in self.records]
        for data in self.current['backend_before']:
            assert bool(data['active']) == self.current['use_gpu']
            if self.current['use_gpu']:
                assert data['completed_revision'] > 0 and data['vertex_count'] > 300
                assert data['overflow_flags'] == 0, 'GPU allocations still overflow after warmup.'
        self.measure_started = self.now()
        self.current['start_world_seconds'] = self.measure_started
        self.current['start_monotonic_seconds'] = time.monotonic()
        self.console('Trace.Bookmark ' + self.region + '_BEGIN')
        self.console('Trace.RegionBegin ' + self.region)
        self.region_open = True
        self.phase = 'measure'
        self.report['phase'] = 'measure'
        self.phase_deadline = time.monotonic() + 180.
        # Do not write JSON or collect diagnostics after the region starts.

    def finish_measurement(self):
        self.console('Trace.RegionEnd ' + self.region)
        self.console('Trace.Bookmark ' + self.region + '_END')
        self.region_open = False
        self.console('Trace.Stop')
        self.owns_trace = False
        self.current['end_world_seconds'] = self.now()
        self.current['end_monotonic_seconds'] = time.monotonic()
        self.current['backend_after'] = [backend(record['sim']) for record in self.records]
        frames = self.current['frames']
        self.current['whole_frame_ms'] = summary([frame['slate_ms'] for frame in frames])
        self.current['game_delta_ms'] = summary([frame['game_ms'] for frame in frames])
        self.current['wall_interval_ms'] = summary([frame['wall_ms'] for frame in frames])
        for index, record in enumerate(self.records):
            before = self.current['backend_before'][index]
            after = self.current['backend_after'][index]
            cpu_steps = after['cpu_solver_steps'] - before['cpu_solver_steps']
            gpu_steps = after['gpu_solver_steps'] - before['gpu_solver_steps']
            proof = {'actor': record['path'], 'native_hops_started_during_measurement': record['measured_hops'],
                     'native_airborne_frames': record['measured_airborne_frames'], 'windup_seen': record['windup_seen'],
                     'cpu_step_delta': cpu_steps, 'gpu_step_delta': gpu_steps,
                     'cpu_steps_per_sampled_frame': cpu_steps / len(frames),
                     'gpu_steps_per_sampled_frame': gpu_steps / len(frames),
                     'final_location': vector(record['actor'].get_actor_location())}
            self.current['hop_evidence'].append(proof)
            assert record['measured_hops'] >= 2 and record['measured_airborne_frames'] >= 8, 'No sustained native AI hops: ' + repr(proof)
            assert before['particles'] == after['particles'], 'Particle mass changed during the fixed workload.'
            if self.current['use_gpu']:
                assert after['active'] and gpu_steps > 0 and cpu_steps == 0, 'GPU trial used CPU stepping: ' + repr(proof)
                assert after['completed_revision'] > before['completed_revision'] and after['vertex_count'] > 300
                assert after['overflow_flags'] == 0
            else:
                assert not after['active'] and cpu_steps > 0 and gpu_steps == 0, 'CPU trial did not prove CPU stepping: ' + repr(proof)
        self.trace_wait_started = time.monotonic()
        self.transition('trace_flush', 20.)

    def complete_case(self):
        assert self.trace_path.is_file() and self.trace_path.stat().st_size > 256, 'Trace output is missing/empty: ' + str(self.trace_path)
        self.current['trace_size_bytes'] = self.trace_path.stat().st_size
        self.current['passed'] = True
        for actor in self.case_actors:
            if valid(actor):
                actor.destroy_actor()
        self.case_actors = []
        self.records = []
        self.case_index += 1
        if self.case_index == len(self.CASES):
            self.report['comparisons'] = []
            for count in (1, 2, 4):
                cpu = next(row for row in self.report['cases'] if row['name'] == 'cpu_' + str(count))
                gpu = next(row for row in self.report['cases'] if row['name'] == 'gpu_' + str(count))
                assert cpu['profiles'] == gpu['profiles'] and cpu['spawn_locations'] == gpu['spawn_locations']
                self.report['comparisons'].append({'actor_count': count,
                    'cpu_whole_frame_ms': cpu['whole_frame_ms'], 'gpu_whole_frame_ms': gpu['whole_frame_ms'],
                    'cpu_over_gpu_whole_frame_p50_ratio': cpu['whole_frame_ms']['p50_ms'] / gpu['whole_frame_ms']['p50_ms'],
                    'cpu_over_gpu_whole_frame_p95_ratio': cpu['whole_frame_ms']['p95_ms'] / gpu['whole_frame_ms']['p95_ms'],
                    'interpretation': 'End-to-end frame ratio, not solver/GPU kernel speedup; attribute exact scope costs with the paired traces.'})
            self.close()
        else:
            self.cooldown_until = self.now() + 1.
            self.transition('cleanup_settle', 30.)

    def tick(self, dt):
        if self.closed:
            return
        wall = time.monotonic()
        interval_clock = time.perf_counter()
        wall_ms = (interval_clock - self.last_wall) * 1000.
        self.last_wall = interval_clock
        try:
            assert wall < self.deadline and wall < self.phase_deadline, 'Comparison timeout in ' + self.phase
            if self.phase == 'startup':
                self.startup()
                return
            assert self.level.is_in_play_in_editor(), 'PIE ended before the comparison completed.'
            now = self.now()
            if self.last_world_time == now:
                return  # Slate may tick without a new gameplay frame.
            self.last_world_time = now
            if self.records:
                self.drive_and_observe(self.phase == 'measure')
            if self.phase == 'warmup':
                self.warm_frames += 1
                if now - self.warm_started >= self.WARM_GAME_SECONDS and self.warm_frames >= self.WARM_FRAMES:
                    assert all(record['total_hops'] >= 1 for record in self.records), 'Sight AI never launched a native hop.'
                    self.begin_trace()
            elif self.phase == 'trace_connect':
                self.trace_connected()
            elif self.phase == 'trace_settle' and now >= self.trace_ready_at:
                self.begin_measurement()
            elif self.phase == 'measure':
                self.current['frames'].append({'world_seconds': now, 'slate_ms': float(dt) * 1000.,
                    'game_ms': float(unreal.GameplayStatics.get_world_delta_seconds(self.world)) * 1000., 'wall_ms': wall_ms})
                if len(self.current['frames']) >= self.MIN_FRAMES and now - self.measure_started >= self.MIN_GAME_SECONDS:
                    self.finish_measurement()
            elif self.phase == 'trace_flush' and wall - self.trace_wait_started >= .5:
                if self.trace_path.is_file() and self.trace_path.stat().st_size > 256:
                    self.complete_case()
            elif self.phase == 'cleanup_settle' and now >= self.cooldown_until:
                self.begin_case()
        except Exception:
            self.close(traceback.format_exc())

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        if self.callback is not None:
            unreal.unregister_slate_post_tick_callback(self.callback)
        if self.owns_trace:
            if self.region_open:
                self.console('Trace.RegionEnd ' + self.region)
            self.console('Trace.Stop')
            self.owns_trace = False
        for key, value in self.cvars.items():
            self.console('%s %s' % (key, value))
        for channel in set(self.trace.get_enabled_channels()) | self.initial_channels:
            self.trace.toggle_channel(channel, channel in self.initial_channels)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        self.report['status'] = 'failed' if error else 'passed'
        if error:
            self.report['error'] = error
        self.write()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SLIME_GPU_COMPARISON ' + self.report['status'] + ' ' + str(self.output))


previous = getattr(unreal, '_slime_gpu_comparison', None)
assert previous is None or previous.closed, 'A Slime comparison is already running.'
unreal._slime_gpu_comparison = SlimeGPUComparison()
