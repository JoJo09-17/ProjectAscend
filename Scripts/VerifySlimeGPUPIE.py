"""GPU Slime acceptance: real combat/fusion fixtures, GPU proof, images and frame timings.

Run: python Scripts/RunEditorPython.py Scripts/VerifySlimeGPUPIE.py
Only temporary PIE actors/components are changed; no authored asset is saved.
The existing fixture definitions are reused without executing their auto-launchers.
Results: Saved/SlimeGPUPIE.json, GPU-prefixed per-suite JSON, and screenshots.
GPU density CCA is the topology observation. It is NOT a CPU triangle readback.
When all numerical checks pass, status is needs_visual_review until the generated
images have been inspected for visible separation/material correctness.
"""
import ast
import json
import math
import time
import traceback
from pathlib import Path

import unreal


def vec(value):
    return [float(value.x), float(value.y), float(value.z)]


def valid(value):
    try:
        return value is not None and unreal.SystemLibrary.is_valid(value)
    except (TypeError, ReferenceError):
        # GC can leave a Python wrapper whose native UObject can no longer be converted.
        return False


def statistics(sim):
    assert hasattr(sim, 'get_gpu_statistics'), 'Build the GPU diagnostics API first.'
    data = json.loads(sim.get_gpu_statistics())
    required = ('active', 'submitted_revision', 'dispatched_revision', 'completed_revision',
                'gpu_solver_steps', 'cpu_solver_steps', 'readback_age_seconds',
                'particles', 'fragments', 'overflow_flags', 'fallback_reason', 'vertex_count')
    assert all(key in data for key in required), 'Incomplete GPU statistics: ' + repr(data)
    return data


def surface(actor):
    cls = unreal.load_class(None, '/Script/AscendSlimeGPU.AscendSlimeSurfaceComponent')
    result = actor.get_component_by_class(cls) if cls else None
    assert result, 'No actual GPU surface component exists on ' + actor.get_path_name()
    return result


def bounds(actor):
    states = actor.get_component_by_class(unreal.SlimeSimulationComponent).get_fragment_states()
    assert states, 'GPU has no visible particle-fragment summary.'
    lower = unreal.Vector(*(min(getattr(state.bounds_min, axis) for state in states) for axis in ('x', 'y', 'z')))
    upper = unreal.Vector(*(max(getattr(state.bounds_max, axis) for state in states) for axis in ('x', 'y', 'z')))
    return (lower + upper) * .5, (upper - lower) * .5


def percentile(values, fraction):
    values = sorted(values)
    return values[min(len(values) - 1, round((len(values) - 1) * fraction))] if values else None


def timing_summary(values):
    return {'frames': len(values), 'mean_ms': sum(values) / max(1, len(values)),
            'p50_ms': percentile(values, .5), 'p95_ms': percentile(values, .95),
            'p99_ms': percentile(values, .99), 'max_ms': max(values, default=0.)}


def fixture_definition(filename, classname):
    path = Path(unreal.Paths.project_dir(), 'Scripts', filename).resolve()
    source = ast.parse(path.read_text(encoding='utf-8-sig'), str(path))
    # These scripts contain imports/helpers/classes and a final automatic launcher.
    # Load declarations only, so this harness owns every PIE session and callback.
    declarations = [node for node in source.body if isinstance(
        node, (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef))]
    namespace = {'__name__': '_gpu_' + classname, '__file__': str(path)}
    exec(compile(ast.Module(body=declarations, type_ignores=[]), str(path), 'exec'), namespace)
    namespace['valid'] = valid
    return namespace[classname]


FragmentFixture = fixture_definition('VerifySlimeFragmentsPIE.py', 'SlimeFragmentsCheck')
FusionFixture = fixture_definition('VerifySlimeFusionPIE.py', 'SlimeFusionCheck')
CombatFixture = fixture_definition('VerifySlimePlayerCombatPIE.py', 'SlimePlayerCombatCheck')


class GPUObservation:
    """Adds GPU-only evidence without replacing the inherited combat assertions."""
    @property
    def output(self):
        return self._gpu_output

    @output.setter
    def output(self, value):
        path = Path(value).resolve()
        self._gpu_output = path.with_name('GPU_' + type(self).__name__ + '_' + path.name)

    def __init__(self):
        self.gpu_actors = []
        self.gpu_samples = []
        self.frame_ms = []
        self.next_gpu_sample = 0.
        self.skip_frame_measurement_until = 0.
        self.gpu_started_wall = time.time()
        super().__init__()
        self.report['gpu_only'] = True
        self.report['surface_evidence'] = 'GPU emitted vertex counter + same-threshold GPU density CCA + SceneCapture images'
        self.report['triangle_readback_performed'] = False
        self.report['visual_review_required'] = True

    def spawn(self, cls, location, rotation=None, scale=None):
        transform = unreal.Transform(location=location, rotation=rotation or unreal.Rotator(),
                                     scale=scale or unreal.Vector(1, 1, 1))
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, str(cls)
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        if sim:
            sim.set_editor_property('use_gpu', True)  # Runtime instance only, before BeginPlay.
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        if sim:
            first = statistics(sim)
            assert first['active'], 'CPU fallback cannot pass GPU verification: ' + first['fallback_reason']
            self.gpu_actors.append({'actor': actor, 'sim': sim, 'path': actor.get_path_name(),
                                    'born': time.monotonic(), 'first': first, 'last': first,
                                    'samples': 0, 'completed_observations': [], 'max_age': 0.})
        return actor

    def observe_gpu(self, dt):
        now = time.monotonic()
        if getattr(self, 'phase', 'startup') != 'startup' and now >= self.skip_frame_measurement_until:
            self.frame_ms.append(float(dt) * 1000.)
        if now < self.next_gpu_sample:
            return
        self.next_gpu_sample = now + .1
        for record in self.gpu_actors:
            actor, sim = record['actor'], record['sim']
            if not valid(actor) or not valid(sim) or actor.is_dead() or not sim.is_active():
                continue
            data = statistics(sim)
            assert data['active'], 'GPU stopped/fell back while a living body remained: ' + repr(data)
            assert data['cpu_solver_steps'] == record['first']['cpu_solver_steps'], 'CPU solver ran during a GPU-only fixture.'
            record['last'] = data
            record['samples'] += 1
            record['max_age'] = max(record['max_age'], data['readback_age_seconds'])
            if data['completed_revision'] > 0 and data['overflow_flags'] == 0:
                record['completed_observations'].append(data['completed_revision'])
            self.gpu_samples.append({'phase': self.phase, 'actor': record['path'],
                                     'wall_elapsed': time.time() - self.gpu_started_wall, **data})
            if now - record['born'] > 5.:
                assert data['gpu_solver_steps'] > 0 and data['completed_revision'] > 0, 'No completed GPU solve/readback after five seconds.'
                assert data['vertex_count'] > 300, 'The GPU ran but emitted no drawable Slime surface.'

    def tick(self, dt):
        if self.closed:
            return
        try:
            self.observe_gpu(dt)
        except Exception:
            self.close(traceback.format_exc())
            return
        super().tick(dt)

    def capture(self, label, actors=None):
        actors = [actor for actor in (actors or [self.target]) if valid(actor)]
        assert actors
        boxes = [bounds(actor) for actor in actors]
        lower = unreal.Vector(*(min(getattr(center, axis) - getattr(extent, axis) for center, extent in boxes) for axis in ('x', 'y', 'z')))
        upper = unreal.Vector(*(max(getattr(center, axis) + getattr(extent, axis) for center, extent in boxes) for axis in ('x', 'y', 'z')))
        center = (lower + upper) * .5
        framing = max(110., (upper - lower).length() * .5)
        location = center + unreal.Vector(-2.4, -3.2, 1.8) * framing
        rotation = unreal.MathLibrary.find_look_at_rotation(location, center)
        if not valid(getattr(self, 'capture_actor', None)):
            self.capture_actor = self.spawn(unreal.SceneCapture2D, location, rotation)
            self.capture_component = self.capture_actor.get_component_by_class(unreal.SceneCaptureComponent2D)
            self.render_target = unreal.RenderingLibrary.create_render_target2d(self.world, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            for key, value in [('texture_target', self.render_target), ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR),
                               ('capture_every_frame', False), ('capture_on_movement', False), ('fov_angle', 50.)]:
                self.capture_component.set_editor_property(key, value)
        self.capture_actor.set_actor_location(location, False, True)
        self.capture_actor.set_actor_rotation(rotation, True)
        self.capture_component.capture_scene()
        directory = Path(unreal.Paths.project_saved_dir(), 'Screenshots/WindowsEditor').resolve()
        directory.mkdir(parents=True, exist_ok=True)
        path = directory / ('SlimeGPU_' + type(self).__name__ + '_' + label + '.png')
        unreal.RenderingLibrary.export_render_target(self.world, self.render_target, str(path.parent), path.name)
        assert path.is_file() and path.stat().st_size > 100 and path.stat().st_mtime >= self.gpu_started_wall - 1., 'GPU screenshot is missing/stale.'
        entry = {'label': label, 'path': str(path), 'time': self.now()}
        self.report.setdefault('screenshots', []).append(entry if isinstance(self, FusionFixture) else str(path))
        self.skip_frame_measurement_until = time.monotonic() + .5
        return str(path)

    def close(self, error=None):
        if self.closed:
            return
        records = []
        proven = 0
        for record in self.gpu_actors:
            first, last = record['first'], record['last']
            completed = sorted(set(record['completed_observations']))
            proof = (len(completed) >= 2 and last['gpu_solver_steps'] > first['gpu_solver_steps']
                     and last['cpu_solver_steps'] == first['cpu_solver_steps'] and last['vertex_count'] > 300
                     and last['overflow_flags'] == 0)
            proven += int(proof)
            records.append({'actor': record['path'], 'first': first, 'last': last, 'samples': record['samples'],
                            'distinct_completed_snapshots': len(completed), 'gpu_proven': proof,
                            'max_readback_age_seconds': record['max_age']})
        if not proven and not error:
            error = 'No body demonstrated advancing completed GPU snapshots/steps with zero CPU solver steps and actual emitted geometry.'
        self.report['gpu_evidence'] = {'actors': records, 'samples': self.gpu_samples,
                                       'proven_actor_count': proven, 'cpu_fallback_is_a_failure': True}
        self.report['frame_timing'] = {**timing_summary(self.frame_ms),
            'scope': 'PIE/Slate frame delta, including gameplay and rendering; not GPU kernel milliseconds',
            'capture_and_following_half_second_excluded': True}
        super().close(error)


class GPUFragmentsCheck(GPUObservation, FragmentFixture):
    def __init__(self):
        self.cut_visible_since = None
        self.cut_visible_revisions = set()
        super().__init__()
        self.report.update(natural_recontact_allowed=True,
            controlled_independence_fixture_used=False,
            cut_observation='A real sword must produce two substantial visible groups for at least 0.12 seconds across two completed GPU snapshots; then capture the actual cut before natural recontact.',
            independence_fixture='After the real sword case passes and 1.2 seconds of natural settling, an explicit stronger physical cut prepares a persistent detached body for separate native-hop and real-sword-hit tests. It cannot satisfy a failed real-sword-cut case.',
            recontact_baselines={
                'cpu': str(Path(unreal.Paths.project_saved_dir(), 'SlimeGPURecontactBaseline_CPU.json').resolve()),
                'gpu': str(Path(unreal.Paths.project_saved_dir(), 'SlimeGPURecontactBaseline_GPU.json').resolve()),
                'finding': 'CPU and GPU both visibly separated during the hit, then recontacted before the old post-montage 1.2-second observation.'})

    def tick(self, dt):
        super().tick(dt)
        if self.closed:
            return
        try:
            if self.phase == 'independence_natural_settle':
                if self.now() < self.until:
                    return
                assert self.cut_row['passed'], 'A controlled fixture cannot replace a failed real sword cut.'
                strength = max(24., self.profile.hit_split_strength)
                self.independence_fixture_row = self.row('controlled_cut_for_independent_motion_fixture')
                self.independence_fixture_row.update(
                    driver='explicit force_cut_split; fixture preparation, not a player sword attack',
                    real_sword_cut_already_passed=True, natural_settle_seconds=1.2,
                    does_not_replace_real_sword_cut=True, strength=strength,
                    before=self.fragments(), health_before=self.widget.get_current_health())
                self.report['controlled_independence_fixture_used'] = True
                self.sim.force_cut_split(self.sim.get_controlled_center_world(), unreal.Vector(1, 0, 0),
                                         self.profile.hit_split_radius, strength, True)
                self.until = self.now() + 1.5
                self.phase_to('independence_fixture_settle')
                return
            if self.phase == 'independence_fixture_settle':
                if self.now() < self.until:
                    return
                states = self.fragments()
                visible = self.visible_islands()
                assert self.detached(states) and visible['substantial_island_count'] >= 2, 'The independent-motion fixture has no persistent visible detached body.'
                assert self.sim.get_simulation_particle_count() == self.initial_particles, 'Fixture preparation discarded particle mass.'
                assert self.widget.get_current_health() == self.independence_fixture_row['health_before'], 'Physical fixture preparation unexpectedly changed health.'
                self.independence_fixture_row.update(after=states, surface=visible,
                    screenshot=self.capture('controlled_independence_fixture_cut'), passed=True)
                self.start_hops()
                return
            if self.phase not in ('swing', 'swing_finish') or self.swing_kind != 'body':
                return
            states = self.fragments()
            substantial = [state for state in states if state['particle_count'] >= self.min_fragment_particles]
            if len(substantial) < 2 or not self.detached(states):
                self.cut_visible_since = None
                self.cut_visible_revisions.clear()
                return
            data = statistics(self.sim)
            assert data['overflow_flags'] == 0 and data['vertex_count'] > 300
            if self.cut_visible_since is None:
                self.cut_visible_since = self.now()
            self.cut_visible_revisions.add(data['completed_revision'])
            duration = self.now() - self.cut_visible_since
            if duration < .12 or len(self.cut_visible_revisions) < 2:
                return

            def velocity(groups):
                total = sum(group['particle_count'] for group in groups)
                return [sum(group['particle_count'] * group['velocity'][axis] for group in groups) / max(1, total)
                        for axis in range(3)]

            initial = velocity(self.cut_row['before'])
            impulse = max((math.dist(velocity(sample['fragments']), initial) for sample in self.swing['samples']), default=0.)
            damage = self.swing['health_before'] - self.swing['min_health']
            if damage <= .01 or not self.swing['hit_react_seen'] or impulse <= 10.:
                return
            visible = self.visible_islands()
            assert visible['substantial_island_count'] >= 2
            self.swing.update(health_after=self.widget.get_current_health(), damage=damage,
                              hit_proxies_after=self.hit_proxies())
            self.cut_row.update(swing=self.swing, after=states, surface=visible,
                visible_duration_seconds=duration,
                completed_cut_revisions=sorted(self.cut_visible_revisions),
                max_net_velocity_change=impulse,
                screenshot=self.capture('real_sword_cut_visible_gap'), passed=True,
                player_action_cancelled_after_verified_cut=True)
            # Preserve this real hit's evidence independently of later natural
            # recontact. The motion fixture is prepared only after this case passes.
            self.park_player()
            self.until = self.now() + 1.2
            self.phase_to('independence_natural_settle')
        except Exception:
            self.close(traceback.format_exc())

    def start_hops(self):
        super().start_hops()
        location = self.target.get_actor_location()
        fragment = unreal.Vector(*self.tracked['center'])
        away = unreal.Vector(location.x - fragment.x, location.y - fragment.y, 0.)
        assert away.length() > 1., 'Detached body has no distinct horizontal position for the hop fixture.'
        away = away / away.length()
        # Pursue away from the detached piece, so the two genuine AI hops establish
        # a remote hit fixture instead of accidentally approaching/recombining it.
        destination = location + away * 900.
        destination.z = self.origin.z + self.hero_half_height + 2.
        self.hero.set_actor_location(destination, False, True)
        self.hops_row['pursuit_target'] = vec(destination)
        self.hops_row['pursuit_direction'] = 'away from the tracked detached fragment'

    def prepare_fragment_strike(self):
        self.track_fragment(self.fragments())
        point = self.tracked['center']
        distance_cm = (120., 95., 145.)[self.strike_index]
        self.position_for_swing(point, distance_cm)
        location = self.target.get_actor_location()
        outward = unreal.Vector(point[0] - location.x, point[1] - location.y, 0.)
        assert outward.length() > 1., 'Detached piece has no isolated approach direction.'
        outward = outward / outward.length()
        player = unreal.Vector(point[0], point[1], self.origin.z + self.hero_half_height + 2.) + outward * distance_cm
        self.fragment_strike_yaw = math.degrees(math.atan2(-outward.y, -outward.x))
        facing = unreal.Rotator(pitch=0, yaw=self.fragment_strike_yaw, roll=0)
        self.hero.set_actor_location(player, False, True)
        self.hero.set_actor_rotation(facing, True)
        self.pc.set_control_rotation(facing)
        self.until = self.now() + .5
        self.phase_to('fragment_strike_ready')

    def start_swing(self, kind):
        if kind != 'fragment':
            return super().start_swing(kind)
        # Preserve the adaptive approach yaw; the original fixture assumes +X.
        self.swing_kind = kind
        self.swing = {'health_before': self.widget.get_current_health(), 'window_seen': False,
                      'hit_react_seen': False, 'samples': [], 'montages': [],
                      'hit_proxies_before': self.hit_proxies(),
                      'approach_yaw': self.fragment_strike_yaw}
        self.swing['min_health'] = self.swing['health_before']
        self.swing_started = self.now()
        self.last_health = self.swing['health_before']
        self.next_sample = 0.
        self.swing_previous_fragment = self.tracked.copy()
        facing = unreal.Rotator(pitch=0, yaw=self.fragment_strike_yaw, roll=0)
        self.hero.set_actor_rotation(facing, True)
        self.pc.set_control_rotation(facing)
        assert self.combat.request_attack(False), 'Actual player rejected the light attack.'
        self.phase_to('swing')

    def sample_swing(self):
        super().sample_swing()
        if self.swing_kind == 'fragment' and self.combat.is_damage_window_open():
            hero, actor = self.hero.get_actor_location(), self.target.get_actor_location()
            distance = math.hypot(hero.x - actor.x, hero.y - actor.y)
            self.swing['minimum_main_distance_during_window'] = min(
                self.swing.get('minimum_main_distance_during_window', distance), distance)
            assert distance > 300., 'Real fragment swing approached the main hurtbox during its damage window.'

    def visible_islands(self):
        data = statistics(self.sim)
        states = self.fragments()
        substantial = [state for state in states if state['particle_count'] >= self.min_fragment_particles]
        assert data['vertex_count'] > 300 and data['completed_revision'] > 0, 'GPU geometry/readback is missing.'
        assert surface(self.target).get_material(0), 'The real GPU surface lost its material.'
        return {'vertices': data['vertex_count'], 'triangles': data['vertex_count'] // 3,
                'island_count': len(states), 'substantial_island_count': len(substantial),
                'islands': states, 'topology_source': 'GPU density CCA at the actual rendering threshold',
                'mesh_connected_components_readback': False, 'visual_review_required': True}


class GPUFusionCheck(GPUObservation, FusionFixture):
    def tick(self, dt):
        if self.closed:
            return
        try:
            if self.phase == 'merge_wait':
                living = self.alive()
                if len(living) == 1:
                    self.target = living[0]
                    # Assert gameplay conservation immediately, before waiting for rendering.
                    self.row['immediate'] = self.assert_sum(self.target, self.row['expected'])
                    sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
                    data = statistics(sim)
                    assert data['active'], 'Fusion lost the GPU backend: ' + repr(data)
                    if 'gpu_surface_wait' not in self.row:
                        self.row['gpu_surface_wait'] = {
                            'gameplay_merged_at': self.now(),
                            'first_completed_revision': data['completed_revision']}
                        self.gpu_merge_wait_started = time.monotonic()
                    wait = self.row['gpu_surface_wait']
                    ready = (data['completed_revision'] > wait['first_completed_revision']
                             and data['vertex_count'] > 300 and bool(sim.get_fragment_states()))
                    if not ready:
                        assert time.monotonic() - self.gpu_merge_wait_started < 5., (
                            'Fusion completed, but no subsequent GPU snapshot and drawable surface arrived: ' + repr(data))
                        self.observe_gpu(dt)
                        return
                    wait.update(ready_at=self.now(), ready_statistics=data,
                                wait_seconds=time.monotonic() - self.gpu_merge_wait_started)
            super().tick(dt)
        except Exception:
            self.close(traceback.format_exc())

    def inspect(self, actor):
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        data = statistics(sim)
        mesh = surface(actor)
        assert mesh.get_material(0), 'GPU surface lost its authored material.'
        assert data['active'] and data['vertex_count'] > 300, 'No actual GPU surface was emitted.'
        center, extent = bounds(actor)
        location = actor.get_actor_location()
        body_scale = actor.get_fusion_body_scale()
        assert center.distance(location) < 250. * body_scale, 'Visible GPU body detached from the merged actor.'
        hurtbox = actor.get_editor_property('slime_hurtbox')
        return {**self.mass(actor), 'time': self.now(), 'location': vec(location),
                'up_vector': vec(actor.get_actor_up_vector()), 'blobs': sim.get_blob_count(),
                'simulation_active': sim.is_active(), 'simulation_ticking': sim.is_component_tick_enabled(),
                'controlled_center': vec(sim.get_controlled_center_world()),
                'vertices': data['vertex_count'], 'triangles': data['vertex_count'] // 3,
                'rendered_center': vec(center), 'bounds_origin': vec(center), 'bounds_extent': vec(extent),
                'bounds_source': 'GPU isovalue CCA bounds, not the broad scene-culling bounds',
                'gpu_statistics': data, 'surface_transform': mesh.get_world_transform().export_text(),
                'hurtbox_radius': hurtbox.get_scaled_capsule_radius(),
                'hurtbox_half_height': hurtbox.get_scaled_capsule_half_height(),
                'hurtbox_collision': str(hurtbox.get_collision_enabled())}

    def motion_snapshot(self):
        sample = super().motion_snapshot()
        center, extent = bounds(self.target)
        location = self.target.get_actor_location()
        sample.update(surface_xy_offset_cm=math.hypot(center.x - location.x, center.y - location.y),
                      bounds_origin=vec(center), bounds_extent=vec(extent),
                      surface_bottom_z=center.z - extent.z, surface_top_z=center.z + extent.z,
                      surface_bounds_source='GPU same-threshold CCA')
        return sample

    def sample_attack(self):
        previous_count = len(self.row['samples'])
        super().sample_attack()
        if len(self.row['samples']) > previous_count:
            center, extent = bounds(self.target)
            self.row['samples'][-1].update(bounds_origin=vec(center), bounds_extent=vec(extent),
                                          bounds_source='GPU same-threshold CCA')


class GPUPlayerCombatCheck(GPUObservation, CombatFixture):
    def now(self):
        return unreal.GameplayStatics.get_time_seconds(self.world)

    def sample_kill(self):
        super().sample_kill()
        if not self.row.get('death_seen') or not valid(self.target):
            return
        sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
        self.row.setdefault('death_particle_count', sim.get_simulation_particle_count())
        if sim.is_component_tick_enabled():
            return
        samples = self.row.setdefault('gpu_frozen_samples', [])
        if not samples or self.now() > samples[-1]['time']:
            samples.append({'time': self.now(), **statistics(sim)})

    def finish_kill(self):
        if not self.row.get('death_seen'):
            damages = [strike['health_before'] - strike['health_after']
                       for strike in self.row['strikes'] if strike['health_before'] - strike['health_after'] > .01]
            # Authored damage may change independently of this fixture. Budget real
            # attacks from observed damage, with room for two misses and a hard cap.
            budget = min(12, max(6, math.ceil(self.row['health_before'] / min(damages)) + 2)) if damages else 6
            self.row['real_attack_budget'] = budget
            self.row['attack_budget_source'] = 'initial HP / minimum positive observed real-sword damage + two; maximum twelve'
            if len(self.row['strikes']) < budget:
                self.reset_player()
                location = self.target.get_actor_location()
                location.x, location.y = self.origin.x + 120., self.origin.y
                self.target.set_actor_location(location, False, True)
                self.target.set_actor_rotation(unreal.Rotator(pitch=0, yaw=180, roll=0), True)
                self.target.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
                self.settle_until = self.now() + .35
                self.transition('kill_ready', 8.)
                return
        if self.row.get('death_seen'):
            sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
            samples = self.row.get('gpu_frozen_samples', [])
            # Three observations prove two stopped frame intervals. A queued
            # pre-deactivation frame may finish before this stable tail begins.
            stable = len(samples) >= 3 and len({sample['gpu_solver_steps'] for sample in samples[-3:]}) == 1
            if not stable:
                assert self.now() < self.kill_stop_check_at + 1., 'GPU solver continued advancing after corpse settling stopped.'
                return
            mesh = surface(self.target)
            assert not sim.is_component_tick_enabled(), 'Corpse simulation kept ticking.'
            assert hasattr(mesh, 'is_surface_registered'), 'Build the surface registration diagnostic before corpse QA.'
            assert mesh.is_surface_registered() and mesh.is_visible(), 'Frozen corpse lost its registered visible GPU surface.'
            data = statistics(sim)
            assert data['vertex_count'] > 0, 'Frozen corpse lost its actual generated geometry.'
            assert sim.get_simulation_particle_count() == self.row['death_particle_count'], 'Death discarded physical particle mass.'
            self.row.update(gpu_corpse_registered=True, gpu_corpse_visible=True,
                            gpu_corpse_statistics=data, gpu_corpse_mass_preserved=True,
                            gpu_corpse_frozen_screenshot=self.capture('corpse_frozen'))
        super().finish_kill()


class GPULoadCheck(GPUObservation, FragmentFixture):
    """Fixed visible 1/2/4-body workloads; captures happen before timed windows."""
    COUNTS = (1, 2, 4)

    def startup(self):
        self.world = self.editor.get_game_world()
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0) if self.world else None
        hero = self.pc.get_controlled_pawn() if self.pc else None
        if not hero:
            return
        hero.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
        hero.set_actor_location(unreal.Vector(10000, 14000, 10100), False, True)
        self.origin = unreal.Vector(10000, 10000, 10000)
        floor = self.spawn(unreal.StaticMeshActor, self.origin - unreal.Vector(0, 0, 50), scale=unreal.Vector(60, 60, 1))
        mesh = floor.get_component_by_class(unreal.StaticMeshComponent)
        mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert mesh.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
        mesh.set_collision_profile_name('BlockAll')
        self.spawn(unreal.DirectionalLight, self.origin + unreal.Vector(0, 0, 700), unreal.Rotator(pitch=-50, yaw=-30, roll=0))
        self.spawn(unreal.SkyLight, self.origin + unreal.Vector(0, 0, 600))
        camera_location = self.origin + unreal.Vector(525, -1600, 700)
        camera = self.spawn(unreal.CameraActor, camera_location,
                            unreal.MathLibrary.find_look_at_rotation(camera_location, self.origin + unreal.Vector(525, 0, 40)))
        self.pc.set_view_target_with_blend(camera, 0.)
        self.pc.set_actor_tick_enabled(False)
        self.cls = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
        assert self.cls
        self.load_actors = []
        self.load_index = 0
        self.report['load_samples'] = []
        self.report['performance_scope'] = 'Full editor PIE frame time; no claim of isolated GPU kernel time or CPU-vs-GPU speedup.'
        self.begin_load()

    def begin_load(self):
        count = self.COUNTS[self.load_index]
        while len(self.load_actors) < count:
            actor = self.spawn(self.cls, self.origin + unreal.Vector(len(self.load_actors) * 350., 0, 46.))
            actor.get_controller().set_actor_tick_enabled(False)
            actor.cancel_slime_attack()
            self.load_actors.append(actor)
        self.target = self.load_actors[0]
        self.until = self.now() + 2.
        self.phase_to('load_warm', 25.)

    def tick(self, dt):
        if self.closed:
            return
        try:
            self.observe_gpu(dt)
            assert time.monotonic() < self.deadline and time.monotonic() < self.phase_deadline, 'GPU load test timed out.'
            if self.phase == 'startup':
                self.startup()
            elif self.phase == 'load_warm' and self.now() >= self.until:
                for actor in self.load_actors:
                    data = statistics(actor.get_component_by_class(unreal.SlimeSimulationComponent))
                    assert data['active'] and data['completed_revision'] > 0 and data['vertex_count'] > 300
                shot = self.capture('load_%d' % len(self.load_actors), self.load_actors)
                self.current_load = {'name': 'gpu_load_%d' % len(self.load_actors), 'passed': False,
                                     'actors': len(self.load_actors), 'screenshot': shot, 'frame_ms': []}
                self.report['cases'].append(self.current_load)
                self.until = self.now() + .6
                self.phase_to('load_capture_settle')
            elif self.phase == 'load_capture_settle' and self.now() >= self.until:
                self.until = self.now() + 6.
                self.phase_to('load_measure', 30.)
            elif self.phase == 'load_measure':
                self.current_load['frame_ms'].append(float(dt) * 1000.)
                if self.now() >= self.until:
                    timings = self.current_load['frame_ms']
                    assert len(timings) >= 30, 'Fewer than 30 frames were observed in a six-second GPU workload.'
                    self.current_load.update(timing_summary(timings))
                    self.current_load['gpu_after'] = [statistics(actor.get_component_by_class(unreal.SlimeSimulationComponent)) for actor in self.load_actors]
                    assert all(row['overflow_flags'] == 0 for row in self.current_load['gpu_after']), 'GPU workload still overflows after warmup.'
                    self.current_load['passed'] = True
                    self.load_index += 1
                    if self.load_index == len(self.COUNTS):
                        self.close()
                    else:
                        self.begin_load()
        except Exception:
            self.close(traceback.format_exc())


class SlimeGPUAcceptance:
    SUITES = (GPULoadCheck, GPUFragmentsCheck, GPUFusionCheck, GPUPlayerCombatCheck)

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the existing PIE session first.'
        self.closed = False
        self.index = 0
        self.suite = None
        self.until = 0.
        self.deadline = time.monotonic() + 1200.
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeGPUPIE.json').resolve()
        self.report = {'status': 'running', 'suites': [], 'cpu_fallback_is_a_failure': True,
                       'asset_mutations': False, 'visual_review_required': True,
                       'review': 'Inspect GPU cut and detached-hit PNGs for visible separation/material, plus native-hop PNGs. GPU density CCA is not triangle readback.'}
        self.write()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def write(self):
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def tick(self, dt):
        try:
            assert time.monotonic() < self.deadline, 'GPU acceptance overall timeout.'
            if self.suite is not None:
                if not self.suite.closed:
                    return
                row = {'name': type(self.suite).__name__, 'output': str(self.suite.output),
                       'status': self.suite.report['status'], 'report': self.suite.report}
                self.report['suites'].append(row)
                self.index += 1
                self.suite = None
                self.until = time.monotonic() + 1.
                self.write()
            if self.level.is_in_play_in_editor() or time.monotonic() < self.until:
                return
            if self.index >= len(self.SUITES):
                passed = all(row['status'] == 'passed' for row in self.report['suites'])
                self.report['automated_status'] = 'passed' if passed else 'failed'
                self.report['status'] = 'needs_visual_review' if passed else 'failed'
                self.close()
                return
            self.suite = self.SUITES[self.index]()
            self.report['active_suite'] = type(self.suite).__name__
            self.write()
        except Exception:
            self.report.update(status='failed', error=traceback.format_exc())
            if self.suite and not self.suite.closed:
                self.suite.close(self.report['error'])
            self.close()

    def close(self):
        if self.closed:
            return
        self.closed = True
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.write()
        unreal.log('SLIME_GPU_PIE ' + self.report['status'] + ' ' + str(self.output))


previous = getattr(unreal, '_slime_gpu_check', None)
assert previous is None or previous.closed, 'A Slime GPU acceptance run is already active.'
unreal._slime_gpu_check = SlimeGPUAcceptance()
