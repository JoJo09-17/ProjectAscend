"""Real sword cuts, independent fragment motion, and real fragment hits in PIE.

Run through RunEditorPython.py. Uses authored profiles, temporary runtime actors,
and real montage/notify sweeps. A failed sword cut may use a clearly labelled
forced-cut diagnostic fixture; it can never turn the real-sword case into a pass.
"""
import json
import math
import time
import traceback
from pathlib import Path

import unreal


def vec(value):
    return [float(value.x), float(value.y), float(value.z)]


def distance(a, b):
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(3)))


def xy_distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def weighted(states, key):
    total = sum(state['particle_count'] for state in states)
    return [sum(state[key][axis] * state['particle_count'] for state in states) / max(total, 1) for axis in range(3)]


class SlimeFragmentsCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 240.
        self.phase_deadline = time.monotonic() + 35.
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeFragmentsPIE.json').resolve()
        self.shot_dir = Path(unreal.Paths.project_saved_dir(), 'Screenshots/WindowsEditor').resolve()
        self.shot_dir.mkdir(parents=True, exist_ok=True)
        self.report = {'status': 'running', 'damage_driver': 'real player request_attack -> montage -> notify -> blade sweep',
                       'cases': [], 'screenshots': [], 'forced_fixture_used': False}
        self.capture_actor = None
        self.write()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def now(self):
        return unreal.GameplayStatics.get_time_seconds(self.world)

    def write(self):
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def phase_to(self, name, timeout=35.):
        self.phase = name
        self.phase_deadline = time.monotonic() + timeout
        self.report['last_phase'] = name
        self.write()

    def row(self, name):
        result = {'name': name, 'passed': False}
        self.report['cases'].append(result)
        return result

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        self.report['last_phase'] = self.phase
        self.report['status'] = 'passed' if not error and all(row['passed'] for row in self.report['cases']) else 'failed'
        if error:
            self.report['error'] = error
        self.write()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SLIME_FRAGMENTS_PIE ' + self.report['status'] + ' ' + str(self.output))

    def spawn(self, cls, location, rotation=None, scale=None):
        transform = unreal.Transform(location=location, rotation=rotation or unreal.Rotator(),
                                     scale=scale or unreal.Vector(1, 1, 1))
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, str(cls)
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        return actor

    def fragments(self):
        return [{'id': int(state.id), 'particle_count': int(state.particle_count),
                 'center': vec(state.center), 'velocity': vec(state.velocity),
                 'bounds_min': vec(state.bounds_min), 'bounds_max': vec(state.bounds_max),
                 'controlled': bool(state.controlled)} for state in self.sim.get_fragment_states()]

    def detached(self, states):
        return [state for state in states if not state['controlled'] and state['particle_count'] >= self.min_fragment_particles]

    def hit_proxies(self):
        result = []
        for proxy in self.target.get_components_by_class(unreal.BoxComponent):
            if not proxy.component_has_tag('SlimeBodyHitProxy'):
                continue
            center, extent, _ = unreal.SystemLibrary.get_component_bounds(proxy)
            result.append({'center': vec(center), 'extent': vec(extent),
                           'collision': str(proxy.get_collision_enabled())})
        return result

    def track_fragment(self, states):
        candidates = self.detached(states)
        assert candidates, 'The detached fragment vanished or was reassigned to the controlled body.'
        # IDs are reconstruction indices and can change between frames. Match by
        # world continuity and particle mass, never by a stale index alone.
        previous = self.tracked
        predicted = [previous['center'][i] + previous['velocity'][i] * min(self.now() - self.track_time, .1) for i in range(3)]
        candidates.sort(key=lambda state: distance(state['center'], predicted)
                        + 12. * abs(math.log(max(state['particle_count'], 1) / max(previous['particle_count'], 1))))
        selected = candidates[0]
        assert distance(selected['center'], predicted) < 100., 'Fragment correspondence jumped to another distant body.'
        self.tracked, self.track_time = selected, self.now()
        return selected

    def visible_islands(self):
        vertices, indices, _, _, _ = unreal.ProceduralMeshLibrary.get_section_from_procedural_mesh(self.surface, 0)
        assert len(vertices) > 100 and len(indices) > 300, 'Slime has no rendered surface.'
        # Marching cubes emits duplicated triangle vertices. Weld at 0.1 cm,
        # then count connected triangle islands in the actual rendered mesh.
        parent = list(range(len(indices) // 3))
        first = {}

        def root(index):
            while parent[index] != index:
                parent[index] = parent[parent[index]]
                index = parent[index]
            return index

        for triangle in range(len(parent)):
            for offset in range(3):
                point = vertices[indices[triangle * 3 + offset]]
                key = tuple(round(value * 10.) for value in (point.x, point.y, point.z))
                if key in first:
                    parent[root(triangle)] = root(first[key])
                else:
                    first[key] = triangle
        groups = {}
        for triangle in range(len(parent)):
            group = groups.setdefault(root(triangle), {'triangles': 0, 'min': [math.inf] * 3, 'max': [-math.inf] * 3})
            group['triangles'] += 1
            for offset in range(3):
                point = vec(vertices[indices[triangle * 3 + offset]])
                for axis in range(3):
                    group['min'][axis] = min(group['min'][axis], point[axis])
                    group['max'][axis] = max(group['max'][axis], point[axis])
        islands = sorted(groups.values(), key=lambda item: item['triangles'], reverse=True)
        substantial = [item for item in islands if item['triangles'] >= max(40, len(parent) * .05)]
        return {'vertices': len(vertices), 'triangles': len(parent), 'island_count': len(islands),
                'substantial_island_count': len(substantial), 'islands': islands[:16]}

    def capture(self, label):
        center, extent, _ = unreal.SystemLibrary.get_component_bounds(self.surface)
        framing = max(110., extent.length())
        location = center + unreal.Vector(-2.4, -3.2, 1.8) * framing
        rotation = unreal.MathLibrary.find_look_at_rotation(location, center)
        if not self.capture_actor:
            self.capture_actor = self.spawn(unreal.SceneCapture2D, location, rotation)
            self.capture_component = self.capture_actor.get_component_by_class(unreal.SceneCaptureComponent2D)
            self.render_target = unreal.RenderingLibrary.create_render_target2d(self.world, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            for key, value in [('texture_target', self.render_target), ('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR),
                               ('capture_every_frame', False), ('capture_on_movement', False), ('fov_angle', 50.)]:
                self.capture_component.set_editor_property(key, value)
        self.capture_actor.set_actor_location(location, False, True)
        self.capture_actor.set_actor_rotation(rotation, True)
        self.capture_component.capture_scene()
        path = self.shot_dir / ('SlimeFragments_' + label + '.png')
        unreal.RenderingLibrary.export_render_target(self.world, self.render_target, str(path.parent), path.name)
        self.report['screenshots'].append(str(path))
        return str(path)

    def park_player(self):
        self.combat.cancel_attack()
        self.anim.montage_stop(0.)
        self.hero_movement.stop_movement_immediately()
        self.hero_movement.disable_movement()
        self.hero.set_actor_location(self.origin + unreal.Vector(0, 2400, self.hero_half_height + 2.), False, True)

    def position_for_swing(self, point, distance_cm=120.):
        self.combat.cancel_attack()
        self.anim.montage_stop(0.)
        self.hero_movement.stop_movement_immediately()
        self.hero.consume_movement_input_vector()
        self.hero.set_actor_location(unreal.Vector(point[0] - distance_cm, point[1], self.origin.z + self.hero_half_height + 2.), False, True)
        self.hero.set_actor_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0), True)
        self.pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0))
        self.hero_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def start_swing(self, kind):
        self.swing_kind = kind
        self.swing = {'health_before': self.widget.get_current_health(), 'window_seen': False,
                      'hit_react_seen': False, 'samples': [], 'montages': [],
                      'hit_proxies_before': self.hit_proxies()}
        self.swing['min_health'] = self.swing['health_before']
        self.swing_started = self.now()
        self.last_health = self.swing['health_before']
        self.next_sample = 0.
        self.swing_previous_fragment = self.tracked.copy() if kind == 'fragment' else None
        self.hero.set_actor_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0), True)
        self.pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0))
        assert self.combat.request_attack(False), 'Actual player rejected the light attack.'
        self.phase_to('swing')

    def sample_swing(self):
        states = self.fragments()
        health = self.widget.get_current_health()
        window = self.combat.is_damage_window_open()
        self.swing['window_seen'] |= window
        self.swing['hit_react_seen'] |= self.target.is_hit_reacting()
        self.swing['min_health'] = min(self.swing['min_health'], health)
        active = self.anim.get_current_active_montage()
        if active and active.get_path_name() not in self.swing['montages']:
            self.swing['montages'].append(active.get_path_name())
        tracked = self.track_fragment(states) if self.swing_kind == 'fragment' else None
        if self.now() >= self.next_sample or health != self.last_health:
            self.next_sample = self.now() + .03
            self.swing['samples'].append({'elapsed': self.now() - self.swing_started, 'health': health,
                'window': window, 'hit_count': self.combat.get_hit_count(), 'fragments': states,
                'tracked': tracked, 'player': vec(self.hero.get_actor_location()),
                'player_yaw': self.hero.get_actor_rotation().yaw, 'actor': vec(self.target.get_actor_location())})
        if health < self.last_health:
            self.swing['damage_observed_at'] = self.now()
            self.swing['damage_elapsed'] = self.now() - self.swing_started
            if self.swing_previous_fragment:
                self.swing['pre_damage_fragment'] = self.swing_previous_fragment
        self.swing_previous_fragment = tracked
        self.last_health = health

    def start_hops(self):
        self.park_player()
        self.hops_row = self.row('detached_fragment_ignores_native_body_hops')
        self.hops_row.update(samples=[], hops=[], windup_seen=False)
        states = self.fragments()
        candidates = self.detached(states)
        assert candidates, 'No substantial detached fragment remains for the independence test.'
        self.tracked = max(candidates, key=lambda item: item['particle_count'])
        self.track_time = self.now()
        self.hops_row['fragment_before'] = self.tracked.copy()
        self.hops_row['actor_before'] = vec(self.target.get_actor_location())
        self.current_hop = None
        self.was_airborne = False
        self.target_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.target.cancel_slime_attack()
        location = self.target.get_actor_location()
        self.hero.set_actor_location(unreal.Vector(location.x + 900., location.y, self.origin.z + self.hero_half_height + 2.), False, True)
        self.until = self.now() + .6
        self.ready_wall = time.monotonic() + .3
        self.phase_to('hop_ready')

    def hop_sample(self):
        states = self.fragments()
        detached = self.track_fragment(states)
        controlled = next((state for state in states if state['controlled']), None)
        assert controlled, 'Slime lost its controlled particle group.'
        return {'time': self.now(), 'actor': vec(self.target.get_actor_location()),
                'velocity': vec(self.target.get_velocity()), 'controlled': controlled, 'detached': detached,
                'airborne': self.target_movement.is_falling(),
                'native_hop': self.target.is_slime_hop_airborne(), 'windup': self.target.is_slime_hop_winding_up()}

    def sample_hops(self):
        sample = self.hop_sample()
        sample['frame_dt'] = self.now() - self.last_hop_time
        self.last_hop_time = self.now()
        sample['actor_delta_z'] = sample['actor'][2] - self.ground_reference['actor'][2]
        sample['body_delta_z'] = sample['controlled']['center'][2] - self.ground_reference['controlled']['center'][2]
        sample['fragment_delta_z'] = sample['detached']['center'][2] - self.ground_reference['detached']['center'][2]
        self.hops_row['windup_seen'] |= sample['windup']
        if sample['airborne'] and not self.was_airborne:
            assert sample['native_hop'], 'The body fell/was externally launched instead of using its authored AI hop.'
            self.current_hop = {'number': len(self.hops_row['hops']) + 1, 'samples': []}
            self.hops_row['hops'].append(self.current_hop)
        if self.current_hop:
            hop = self.current_hop
            hop['samples'].append(sample)
            if hop['number'] == 1 and sample['airborne'] and sample['actor_delta_z'] > 25. and sample['velocity'][2] <= 40. and not hop.get('screenshot'):
                hop['screenshot'] = self.capture('native_hop_1_apex')
            if not sample['airborne'] and self.was_airborne:
                airborne = [entry for entry in hop['samples'] if entry['airborne']]
                for key in ('actor_delta_z', 'body_delta_z', 'fragment_delta_z'):
                    hop['max_' + key] = max(entry[key] for entry in airborne)
                hop['completed'] = True
                self.current_hop = None
        self.hops_row['samples'].append(sample)
        self.was_airborne = sample['airborne']
        if not sample['airborne'] and not sample['windup'] and self.current_hop is None:
            self.ground_reference = sample
        if len(self.hops_row['hops']) < 2 or not self.hops_row['hops'][-1].get('completed'):
            return False
        self.controller.set_actor_tick_enabled(False)
        self.controller.stop_movement()
        self.target.cancel_slime_attack()
        self.hops_row['actor_travel_xy'] = xy_distance(sample['actor'], self.hops_row['actor_before'])
        self.hops_row['fragment_travel_xy'] = xy_distance(sample['detached']['center'], self.hops_row['fragment_before']['center'])
        self.hops_row['fragment_after'] = sample['detached']
        self.hops_row['screenshot_after'] = self.capture('body_hopped_fragment_stayed')
        assert self.hops_row['windup_seen'] and self.hops_row['actor_travel_xy'] > 100., 'Real AI did not perform two pursuing hops.'
        for hop in self.hops_row['hops']:
            assert hop['max_actor_delta_z'] > 20. and hop['max_body_delta_z'] > 10., 'The controlled body did not follow its actual hop.'
            assert hop['max_fragment_delta_z'] < max(10., hop['max_actor_delta_z'] * .3), 'Detached fragment inherited the body hop.'
        assert self.hops_row['fragment_travel_xy'] < max(40., self.hops_row['actor_travel_xy'] * .25), 'Detached fragment was dragged along with its former owner.'
        self.hops_row['passed'] = True
        self.park_player()
        return True

    def startup(self):
        self.world = self.editor.get_game_world()
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0) if self.world else None
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        if not self.hero:
            return
        self.hero_movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        self.hero_movement.disable_movement()
        self.hero.set_actor_location(unreal.Vector(10000, 12400, 10100), False, True)
        assert not self.hero.is_dead(), 'Player died before the isolated fixture was ready.'
        self.pc.set_ignore_move_input(True)
        self.pc.set_ignore_look_input(True)
        self.pc.disable_input(self.pc)
        self.hero.disable_input(self.pc)
        self.pc.set_actor_tick_enabled(False)
        self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
        assert self.combat and self.combat.profile and self.combat.profile.light_attacks
        mesh = self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        mesh.set_editor_property('enable_update_rate_optimizations', False)
        self.anim = mesh.get_anim_instance()
        if not self.anim:
            return
        self.origin = unreal.Vector(10000, 10000, 10000)
        self.hero_half_height = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        floor = self.spawn(unreal.StaticMeshActor, self.origin - unreal.Vector(0, 0, 50), scale=unreal.Vector(60, 60, 1))
        floor_mesh = floor.get_component_by_class(unreal.StaticMeshComponent)
        floor_mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert floor_mesh.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
        floor_mesh.set_collision_profile_name('BlockAll')
        self.spawn(unreal.DirectionalLight, self.origin + unreal.Vector(0, 0, 700), unreal.Rotator(pitch=-50, yaw=-30, roll=0))
        self.spawn(unreal.SkyLight, self.origin + unreal.Vector(0, 0, 600))
        cls = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
        assert cls
        half_height = unreal.get_default_object(cls).get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        self.target = self.spawn(cls, self.origin + unreal.Vector(120, 0, half_height + 2.), unreal.Rotator(pitch=0, yaw=180, roll=0))
        assert self.target.get_actor_up_vector().z > .99
        self.controller = self.target.get_controller()
        assert self.controller
        self.controller.stop_movement()
        self.controller.set_actor_tick_enabled(False)
        self.target.cancel_slime_attack()
        self.target_movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
        self.target_movement.stop_movement_immediately()
        self.sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
        self.surface = self.target.get_component_by_class(unreal.ProceduralMeshComponent)
        assert hasattr(self.sim, 'get_fragment_states'), 'Build the fragment-observation API before running this test.'
        self.initial_particles = self.sim.get_simulation_particle_count()
        self.min_fragment_particles = max(32, round(self.initial_particles * .06))
        self.profile = self.target.get_slime_profile()
        self.report.update(blueprint=cls.get_path_name(), profile=self.profile.get_path_name(),
                           material=self.surface.get_material(0).get_path_name(),
                           melee_profile=self.combat.profile.get_path_name(), initial_particles=self.initial_particles,
                           profile_values={key: self.profile.get_editor_property(key) for key in ('max_health', 'hit_split_radius', 'hit_split_strength', 'hit_impulse_speed', 'hop_horizontal_speed', 'hop_vertical_speed', 'cut_on_blade_hits', 'blade_cuts_ignore_cooldown', 'hit_proxy_padding')},
                           simulation_values={key: self.sim.get_editor_property(key) for key in ('sim_scale', 'concentration', 'viscosity_strength', 'split_stun_time', 'split_cooldown', 'core_fraction', 'threshold')})
        self.position_for_swing(vec(self.target.get_actor_location()))
        self.until = self.now() + .8
        self.cut_row = self.row('real_sword_visibly_cuts_and_impulses')
        self.phase_to('initial_ready')

    def tick(self, dt):
        if self.closed:
            return
        try:
            assert time.monotonic() < self.deadline, 'Overall fragment verification timed out.'
            assert time.monotonic() < self.phase_deadline, 'Phase timed out: ' + self.phase
            if self.phase == 'startup':
                self.startup()
            elif self.phase == 'initial_ready':
                if self.now() < self.until or self.hero_movement.movement_mode != unreal.MovementMode.MOVE_WALKING or self.target_movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                self.widget = self.target.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
                assert isinstance(self.widget, unreal.AscendAbilitySystemWidget)
                self.cut_row['before'] = self.fragments()
                self.start_swing('body')
            elif self.phase == 'swing':
                self.sample_swing()
                if self.combat.is_attacking():
                    return
                assert not self.combat.is_damage_window_open()
                self.until = self.now() + .25
                self.phase_to('swing_finish')
            elif self.phase == 'swing_finish':
                self.sample_swing()
                if self.now() < self.until:
                    return
                self.swing.update(health_after=self.widget.get_current_health(),
                                  damage=self.swing['health_before'] - self.swing['min_health'],
                                  hit_proxies_after=self.hit_proxies())
                assert self.swing['window_seen'], 'No real montage damage window was observed.'
                if self.swing_kind == 'body':
                    self.cut_row['swing'] = self.swing
                    self.cut_row['after'] = self.fragments()
                    self.cut_row['surface'] = self.visible_islands()
                    self.cut_row['screenshot'] = self.capture('real_sword_cut')
                    initial_velocity = weighted(self.cut_row['before'], 'velocity')
                    self.cut_row['max_net_velocity_change'] = max(distance(weighted(sample['fragments'], 'velocity'), initial_velocity)
                        for sample in self.swing['samples'])
                    self.cut_row['passed'] = (self.swing['damage'] > .01 and self.swing['hit_react_seen']
                        and self.cut_row['max_net_velocity_change'] > 10.
                        and len(self.detached(self.cut_row['after'])) >= 1
                        and self.cut_row['surface']['substantial_island_count'] >= 2)
                    if not self.cut_row['passed']:
                        self.cut_row['failure'] = 'The real sword did not create two substantial visible surface islands and a detached particle group.'
                        self.report['forced_fixture_used'] = True
                        self.diagnostic = self.row('forced_cut_diagnostic_only')
                        self.diagnostic['does_not_replace_failed_real_sword'] = True
                        self.sim.force_cut_split(self.sim.get_controlled_center_world(), unreal.Vector(1, 0, 0), self.profile.hit_split_radius, max(24., self.profile.hit_split_strength), True)
                    self.park_player()
                    self.until = self.now() + 1.5
                    self.phase_to('fragment_settle')
                else:
                    self.fragment_hit_row['strikes'].append(self.swing)
                    if self.swing['damage'] > .01:
                        samples = [sample['tracked'] for sample in self.swing['samples'] if sample['tracked']
                                   and sample['elapsed'] >= self.swing['damage_elapsed']]
                        before = self.swing.get('pre_damage_fragment', self.fragment_hit_row['strike_fragment_before'])
                        velocity_change = max(distance(sample['velocity'], before['velocity']) for sample in samples)
                        displacement = max(distance(sample['center'], before['center']) for sample in samples)
                        self.fragment_hit_row.update(max_velocity_change=velocity_change, max_displacement=displacement,
                            health_after=self.widget.get_current_health(), after=self.fragments(), screenshot=self.capture('detached_fragment_hit'))
                        assert velocity_change > 10. and displacement > 2., 'Fragment took damage but showed no independent physical knockback.'
                        self.fragment_hit_row['passed'] = True
                        assert self.sim.get_simulation_particle_count() == self.initial_particles, 'Cutting/hitting destroyed simulation mass.'
                        self.close()
                    else:
                        self.strike_index += 1
                        assert self.strike_index < 3, 'Three actual light swings at the detached body all missed its damage proxy.'
                        self.prepare_fragment_strike()
            elif self.phase == 'fragment_settle':
                if self.now() < self.until:
                    return
                if self.report['forced_fixture_used']:
                    self.diagnostic.update(fragments=self.fragments(), surface=self.visible_islands())
                    self.diagnostic['passed'] = bool(self.detached(self.diagnostic['fragments']))
                    assert self.diagnostic['passed'], 'Even the diagnostic strong cut did not leave a detached fragment.'
                self.start_hops()
            elif self.phase == 'hop_ready':
                if self.now() < self.until or time.monotonic() < self.ready_wall or self.target_movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                self.ground_reference = self.hop_sample()
                self.last_hop_time = self.now()
                self.controller.set_actor_tick_enabled(True)
                self.phase_to('hops', 60.)
            elif self.phase == 'hops':
                if not self.sample_hops():
                    return
                self.fragment_hit_row = self.row('real_sword_hits_detached_fragment')
                self.fragment_hit_row['strikes'] = []
                self.strike_index = 0
                self.prepare_fragment_strike()
            elif self.phase == 'fragment_strike_ready':
                self.track_fragment(self.fragments())
                if self.now() < self.until or self.hero_movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                self.fragment_hit_row['strike_fragment_before'] = self.tracked.copy()
                assert xy_distance(vec(self.hero.get_actor_location()), vec(self.target.get_actor_location())) > 300., 'Main hurtbox is too close to isolate a fragment-only sword hit.'
                self.start_swing('fragment')
        except Exception:
            self.close(traceback.format_exc())

    def prepare_fragment_strike(self):
        self.track_fragment(self.fragments())
        self.position_for_swing(self.tracked['center'], (120., 95., 145.)[self.strike_index])
        self.until = self.now() + .5
        self.phase_to('fragment_strike_ready')


previous = getattr(unreal, '_slime_fragments_check', None)
assert previous is None or previous.closed, 'A Slime fragments check is already running.'
unreal._slime_fragments_check = SlimeFragmentsCheck()
