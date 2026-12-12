"""Real SkyCity terrain regression; run through Scripts/RunEditorPython.py.

Owns one temporary PIE, travels to L_SkyCity, reproduces seed 1092471260 and
enters room 1 through the dungeon's normal spawner. No level, DA, or Blueprint
is changed. LaunchCharacter is an explicit collision fixture, not an AI claim;
the final strong-cut fixture is not a real-sword combat test.
Outputs Saved/SlimeSkyCityPIE.json and real main-viewport PNGs in Screenshots.
"""
import datetime
import json
import math
import re
import time
import traceback
from pathlib import Path

import unreal


def sky_vector(value):
    return [float(value.x), float(value.y), float(value.z)]


def sky_valid(value):
    try:
        return value is not None and unreal.SystemLibrary.is_valid(value)
    except (TypeError, ReferenceError):
        return False


def sky_hit_point(exported):
    match = re.search(r'ImpactPoint=\(X=([^,]+),Y=([^,]+),Z=([^\)]+)\)', exported)
    return [float(value) for value in match.groups()] if match else None


class SlimeSkyCityCheck:
    SEED = 1092471260
    ROOM = 1
    MAP = '/Game/Maps/SkyCity/L_SkyCity'

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE before SkyCity QA.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.old_throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.handle = None
        self.world = self.dungeon = self.pc = self.hero = self.camera = None
        self.actors = []
        self.initial = {}
        self.phase = 'startup'
        self.deadline = time.monotonic() + 300.
        self.phase_deadline = time.monotonic() + 60.
        self.last_world_time = None
        self.next_sample = 0.
        self.run_id = datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeSkyCityPIE.json').resolve()
        self.shots = Path(unreal.Paths.project_saved_dir(), 'Screenshots').resolve()
        self.shots.mkdir(parents=True, exist_ok=True)
        self.report = {'status': 'running', 'run_id': self.run_id, 'asset_mutations': False,
            'map': self.MAP, 'seed_requested': self.SEED, 'room': self.ROOM,
            'spawning': 'StartNewRun -> DebugVisitRoom(1) -> natural encounter spawner',
            'cases': [], 'screenshots': [], 'visual_review_required': True,
            'grounding_limits': {'center_above_floor_min_cm': 8., 'height_min_cm': 35.,
                'height_over_width_min': .22, 'top_above_floor_min_cm': 30.},
            'sampling_note': 'Fragment bounds include density/MC interpolation padding; their minimum Z is recorded but is not equated to particle-floor penetration.'}
        self.write()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def write(self):
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def phase_to(self, name, timeout=45.):
        self.phase = name
        self.report['phase'] = name
        self.phase_deadline = time.monotonic() + timeout
        self.write()

    def now(self):
        return float(unreal.GameplayStatics.get_time_seconds(self.world))

    def stop_ai(self, actor):
        controller = actor.get_controller()
        if sky_valid(controller):
            controller.stop_movement()
            controller.set_actor_tick_enabled(False)
        actor.cancel_slime_attack()

    def freeze_player(self):
        movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        movement.stop_movement_immediately()
        movement.disable_movement()
        self.hero.disable_input(self.pc)
        self.pc.set_ignore_move_input(True)
        self.pc.set_ignore_look_input(True)
        # Keep PlayerCameraManager updating the real PIE viewport after travel
        # and SetViewTarget. This fixture does not depend on the player's aim.
        self.pc.set_actor_tick_enabled(True)

    def floor(self, actor):
        movement = actor.get_component_by_class(unreal.CharacterMovementComponent)
        exported = movement.get_editor_property('current_floor').export_text()
        point = sky_hit_point(exported)
        return {'impact_point': point, 'floor_z': point[2] if point else None,
                'walkable': 'bWalkableFloor=True' in exported,
                'blocking': 'bBlockingHit=True' in exported, 'export_text': exported}

    def sample(self, actor, full=True):
        assert sky_valid(actor) and not actor.is_dead(), 'Natural encounter Slime disappeared/died.'
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        movement = actor.get_component_by_class(unreal.CharacterMovementComponent)
        states = sim.get_fragment_states()
        fragments = [{'id': state.id, 'particles': state.particle_count,
            'controlled': bool(state.controlled), 'center': sky_vector(state.center),
            'min': sky_vector(state.bounds_min), 'max': sky_vector(state.bounds_max),
            'velocity': sky_vector(state.velocity)} for state in states]
        main = next((state for state in fragments if state['controlled']), None)
        row = {'time': self.now(), 'actor': actor.get_path_name(),
            'position': sky_vector(actor.get_actor_location()), 'velocity': sky_vector(actor.get_velocity()),
            'falling': bool(movement.is_falling()), 'native_hop': bool(actor.is_slime_hop_airborne()),
            'fragments': fragments, 'main': main}
        if main:
            row['height_cm'] = main['max'][2] - main['min'][2]
            row['width_cm'] = max(main['max'][0] - main['min'][0], main['max'][1] - main['min'][1])
            row['height_over_width'] = row['height_cm'] / max(row['width_cm'], 1.)
            row['body_xy_offset_cm'] = math.hypot(main['center'][0] - row['position'][0], main['center'][1] - row['position'][1])
        if full:
            row['floor'] = self.floor(actor)
            row['gpu'] = json.loads(sim.get_gpu_statistics())
            if row['floor']['floor_z'] is not None and 'floor_world_z' in row['gpu']:
                row['solver_floor_minus_character_floor_cm'] = row['gpu']['floor_world_z'] - row['floor']['floor_z']
            if main and row['floor']['floor_z'] is not None:
                row['center_above_floor_cm'] = main['center'][2] - row['floor']['floor_z']
                row['top_above_floor_cm'] = main['max'][2] - row['floor']['floor_z']
        return row

    def grounding_errors(self, row):
        errors = []
        if not row['main']:
            return ['No controlled visible body: ' + row['actor']]
        if row['falling'] or not row['floor']['walkable'] or row['floor']['floor_z'] is None:
            errors.append('No settled walkable CharacterMovement floor: ' + row['actor'])
        else:
            for key, minimum in [('center_above_floor_cm', 8.), ('height_cm', 35.),
                                 ('height_over_width', .22), ('top_above_floor_cm', 30.)]:
                if row.get(key, -math.inf) < minimum:
                    errors.append('%s=%g < %g on %s' % (key, row.get(key, -math.inf), minimum, row['actor']))
        stats = row['gpu']
        if not stats['active'] or stats['gpu_solver_steps'] <= 0 or stats['cpu_solver_steps'] != 0:
            errors.append('Expected actual GPU stepping: ' + row['actor'])
        if stats['completed_revision'] <= 0 or stats['vertex_count'] < 300 or stats['overflow_flags'] != 0:
            errors.append('Invalid/stale GPU surface: ' + row['actor'])
        if stats['readback_age_seconds'] > .5:
            errors.append('GPU summary older than .5 seconds: ' + row['actor'])
        if stats.get('terrain_colliders', 0) <= 0:
            errors.append('Actual procedural terrain collision path was not exercised: ' + row['actor'])
        initial = self.initial.get(row['actor'])
        if initial and stats['particles'] != initial['gpu']['particles']:
            errors.append('Particle mass changed: ' + row['actor'])
        return errors

    def spawn_camera(self):
        statics = unreal.get_default_object(unreal.GameplayStatics)
        transform = unreal.Transform(location=self.target.get_actor_location())
        self.camera = statics.call_method('BeginDeferredActorSpawnFromClass', args=(self.world,
            unreal.CameraActor.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        statics.call_method('FinishSpawningActor', args=(self.camera, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        self.camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view', 60.)
        self.pc.set_view_target_with_blend(self.camera, 0.)

    def point_camera(self):
        states = self.target.get_component_by_class(unreal.SlimeSimulationComponent).get_fragment_states()
        center = self.target.get_actor_location()
        span = 180.
        if states:
            lower = [min(getattr(s.bounds_min, axis) for s in states) for axis in ('x', 'y', 'z')]
            upper = [max(getattr(s.bounds_max, axis) for s in states) for axis in ('x', 'y', 'z')]
            center = unreal.Vector(*[(a + b) * .5 for a, b in zip(lower, upper)])
            span = max(180., upper[0] - lower[0], upper[1] - lower[1])
        distance = max(400., span * 1.3)
        location = center + unreal.Vector(-distance * .8, -distance * .6, distance * .48)
        delta = center - location
        rotation = unreal.Rotator(pitch=math.degrees(math.atan2(delta.z, math.hypot(delta.x, delta.y))),
                                  yaw=math.degrees(math.atan2(delta.y, delta.x)), roll=0.)
        self.camera.set_actor_location_and_rotation(location, rotation, False, True)

    def begin_shot(self, name, next_phase, errors=None):
        self.point_camera()
        self.shot_path = self.shots / ('SlimeSkyCity_' + self.run_id + '_' + name + '.png')
        self.shot_task = unreal.AutomationLibrary.take_high_res_screenshot(
            1280, 720, self.shot_path.as_posix(), camera=self.camera, delay=.1, force_game_view=True)
        self.shot_next = next_phase
        self.shot_errors = errors or []
        self.phase_to('screenshot', 45.)

    def finish_shot(self):
        if not self.shot_task.is_task_done() or not self.shot_path.is_file():
            return
        assert self.shot_path.stat().st_size > 1000, 'Empty screenshot.'
        self.report['screenshots'].append({'path': str(self.shot_path), 'width': 1280, 'height': 720,
            'source': 'AutomationLibrary actual active main viewport; temporary PIE camera',
            'visual_review': 'pending'})
        if self.shot_errors:
            raise AssertionError('; '.join(self.shot_errors))
        if self.shot_next == 'complete':
            self.report['status'] = 'needs_visual_review'
            self.close()
            return
        # Capture can flush loading/rendering; never trigger the launch/cut in
        # that frame. Both game and wall time must settle before the next action.
        self.action_at = self.now() + .75
        self.action_wall = time.monotonic() + .3
        self.phase_to(self.shot_next, 30.)

    def trace_floor(self, center):
        point = unreal.Vector(*center)
        ignored = [actor for actor in self.actors if sky_valid(actor)] + [self.hero]
        hit = unreal.SystemLibrary.line_trace_single(self.world, point + unreal.Vector(0, 0, 500),
            point - unreal.Vector(0, 0, 1500), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True,
            ignored, unreal.DrawDebugTrace.NONE, True)
        if hit is None:
            return None
        exported = hit.export_text()
        return sky_hit_point(exported) if 'bBlockingHit=True' in exported else None

    def tick(self, delta):
        if self.closed:
            return
        try:
            assert time.monotonic() < self.deadline and time.monotonic() < self.phase_deadline, 'Timeout in ' + self.phase
            if self.phase == 'startup':
                self.world = self.editor.get_game_world()
                if self.world:
                    self.phase_to('travel', 100.)
                    unreal.GameplayStatics.open_level(self.world, self.MAP)
                return
            assert self.level.is_in_play_in_editor(), 'PIE ended before SkyCity QA completed.'
            if self.phase == 'travel':
                self.world = self.editor.get_game_world()
                if not self.world or 'L_SkyCity' not in self.world.get_path_name():
                    return
                dungeons = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)
                if not dungeons:
                    return
                assert len(dungeons) == 1, 'Multiple runtime SkyCity dungeons.'
                self.dungeon = dungeons[0]
                self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
                self.hero = self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:
                    return
                self.dungeon.start_new_run(self.SEED)
                self.report['seed_actual'] = self.dungeon.get_editor_property('run_seed')
                assert self.report['seed_actual'] == self.SEED
                self.phase_to('enter_room', 100.)
                return
            if self.phase == 'enter_room':
                if not self.dungeon.debug_visit_room(self.ROOM):
                    return
                self.freeze_player()
                self.phase_to('spawn', 100.)
                self.last_new_actor_at = self.now()
                return
            if self.phase == 'screenshot':
                self.finish_shot()
                return
            now = self.now()
            if now == self.last_world_time:
                return
            self.last_world_time = now
            if self.phase == 'spawn':
                actors = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSlimeCharacter)
                for actor in actors:
                    self.stop_ai(actor)
                    if actor not in self.actors:
                        self.actors.append(actor)
                        self.last_new_actor_at = now
                if not self.actors or now - self.last_new_actor_at < 1.:
                    return
                self.target = sorted(self.actors, key=lambda a: a.get_path_name())[0]
                self.report['run_summary'] = self.dungeon.get_run_summary()
                self.report['spawned_actors'] = [actor.get_path_name() for actor in self.actors]
                self.report['spawned_count'] = len(self.actors)
                # Stay over the same room to avoid dungeon traversal/recovery,
                # but keep the actual player out of sight and attack range.
                self.hero.set_actor_location(self.hero.get_actor_location() + unreal.Vector(0, 0, 700), False, True)
                self.spawn_camera()
                self.point_camera()
                self.initial = {actor.get_path_name(): self.sample(actor) for actor in self.actors}
                self.case = {'name': 'natural_encounter_grounded_five_seconds', 'passed': False,
                             'initial': list(self.initial.values()), 'samples': []}
                self.report['cases'].append(self.case)
                self.started = now
                self.phase_to('ground', 40.)
            elif self.phase == 'ground':
                if now >= self.next_sample:
                    self.next_sample = now + .1
                    self.case['samples'].append([self.sample(actor) for actor in self.actors])
                if now - self.started >= 5.:
                    rows = [self.sample(actor) for actor in self.actors]
                    errors = [error for row in rows for error in self.grounding_errors(row)]
                    self.case.update(after=rows, errors=errors, passed=not errors)
                    self.begin_shot('grounded_5s', 'launch_ready', errors)
            elif self.phase == 'launch_ready' and now >= self.action_at and time.monotonic() >= self.action_wall:
                self.launch_before = self.sample(self.target)
                assert not self.launch_before['falling']
                self.launch_speed = float(self.target.get_slime_profile().get_editor_property('hop_vertical_speed'))
                self.case = {'name': 'real_character_launch_and_terrain_landing', 'passed': False,
                    'driver': 'LaunchCharacter vertical fixture using authored hop_vertical_speed; not native AI initiation',
                    'speed_cm_s': self.launch_speed, 'before': self.launch_before, 'samples': []}
                self.report['cases'].append(self.case)
                self.seen_air = False
                self.target.launch_character(unreal.Vector(0, 0, self.launch_speed), True, True)
                self.started = now
                self.phase_to('launch', 30.)
            elif self.phase == 'launch':
                row = self.sample(self.target, full=False)
                row['actor_delta_z'] = row['position'][2] - self.launch_before['position'][2]
                row['center_delta_z'] = row['main']['center'][2] - self.launch_before['main']['center'][2] if row['main'] else None
                self.case['samples'].append(row)
                self.seen_air |= row['falling']
                if self.seen_air and not row['falling']:
                    self.landed_at = now
                    self.phase_to('landed', 30.)
            elif self.phase == 'landed':
                if now - self.landed_at >= 5.:
                    row = self.sample(self.target)
                    errors = self.grounding_errors(row)
                    airborne = [entry for entry in self.case['samples'] if entry['falling']]
                    self.case['peak_actor_delta_z'] = max((entry['actor_delta_z'] for entry in airborne), default=0.)
                    self.case['peak_body_delta_z'] = max((entry['center_delta_z'] for entry in airborne if entry['center_delta_z'] is not None), default=0.)
                    if self.case['peak_actor_delta_z'] < 20. or self.case['peak_body_delta_z'] < 10.:
                        errors.append('Real launch failed to lift both capsule and visible body.')
                    self.case.update(after=row, errors=errors, passed=not errors)
                    self.begin_shot('after_real_launch_landed_5s', 'cut_ready', errors)
            elif self.phase == 'cut_ready' and now >= self.action_at and time.monotonic() >= self.action_wall:
                sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
                profile = self.target.get_slime_profile()
                self.case = {'name': 'forced_cut_fragment_terrain_collision', 'passed': False,
                    'driver': 'Explicit ForceCutSplit fixture; no applied damage and no real-sword claim',
                    'samples': [], 'detached_floor_samples': 0, 'errors': []}
                self.report['cases'].append(self.case)
                radius = max(120., float(profile.get_editor_property('hit_split_radius')))
                strength = max(24., float(profile.get_editor_property('hit_split_strength')))
                self.case.update(radius_cm=radius, strength=strength)
                sim.force_cut_split(sim.get_controlled_center_world(), unreal.Vector(1, 0, 0), radius, strength, True)
                self.started = now
                self.next_sample = now
                self.phase_to('cut', 25.)
            elif self.phase == 'cut':
                if now >= self.next_sample:
                    self.next_sample = now + .08
                    row = self.sample(self.target)
                    for fragment in row['fragments']:
                        if fragment['controlled'] or fragment['particles'] < 16:
                            continue
                        floor_point = self.trace_floor(fragment['center'])
                        fragment['terrain_hit'] = floor_point
                        if floor_point:
                            separation = fragment['center'][2] - floor_point[2]
                            fragment['center_above_terrain_cm'] = separation
                            self.case['detached_floor_samples'] += 1
                            if separation < -3.:
                                self.case['errors'].append('Detached centroid below actual triangle terrain: %.3f cm' % separation)
                    self.case['samples'].append(row)
                if now - self.started >= 4.:
                    row = self.sample(self.target)
                    if self.case['detached_floor_samples'] < 5:
                        self.case['errors'].append('Fewer than five detached samples over supported real terrain; fixture inconclusive.')
                    if row['gpu']['overflow_flags'] or row['gpu']['vertex_count'] < 300 or row['gpu']['particles'] != self.initial[row['actor']]['gpu']['particles']:
                        self.case['errors'].append('Cut surface/particle/GPU integrity failed.')
                    self.case.update(after=row, passed=not self.case['errors'])
                    self.begin_shot('after_cut_terrain', 'complete', self.case['errors'])
        except Exception:
            self.close(traceback.format_exc())

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        if self.handle is not None:
            unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.old_throttle)
        if error:
            self.report.update(status='failed', error=error)
        self.report['phase'] = self.phase
        self.write()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SLIME_SKY_CITY_PIE ' + self.report['status'] + ' ' + str(self.output))


previous_sky_check = getattr(unreal, '_slime_sky_city_check', None)
assert previous_sky_check is None or previous_sky_check.closed, 'SkyCity QA is already running.'
unreal._slime_sky_city_check = SlimeSkyCityCheck()
