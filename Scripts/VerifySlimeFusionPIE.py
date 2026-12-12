"""Validate automatic Slime fusion in an owned, temporary PIE session.

Run with Scripts/RunEditorPython.py. Uses the current player's real melee profile
and montage/notifies; never applies test damage or edits a level/profile asset.
Results: Saved/SlimeFusionPIE.json and SceneCapture2D PNGs in Screenshots.
"""
import json
import math
import time
import traceback
from pathlib import Path

import unreal


def vector(value):
    return [round(value.x, 4), round(value.y, 4), round(value.z, 4)]


def valid(actor):
    return actor is not None and unreal.SystemLibrary.is_valid(actor)


class SlimeFusionCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 300.
        self.phase_deadline = time.monotonic() + 40.
        self.report = {'status': 'running', 'fusion_driver': 'native actor Tick, 0.1-second scan',
                       'damage_driver': 'AscendMeleeCombatComponent.request_attack',
                       'cases': [], 'screenshots': []}
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeFusionPIE.json').resolve()
        self.shot_dir = Path(unreal.Paths.project_saved_dir(), 'Screenshots/WindowsEditor').resolve()
        self.shot_dir.mkdir(parents=True, exist_ok=True)
        self.fixture = []
        self.controllers = []
        self.widgets = {}
        self.capture_actor = None
        self.started_wall_time = time.time()
        self.write_report()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def write_report(self):
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def transition(self, phase, timeout=40.):
        self.phase = phase
        self.phase_deadline = time.monotonic() + timeout
        self.report['last_phase'] = phase
        self.write_report()

    def now(self):
        return unreal.GameplayStatics.get_time_seconds(self.world)

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        if error:
            self.report.update(status='failed', error=error)
        self.report['last_phase'] = self.phase
        self.write_report()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SLIME_FUSION_PIE ' + self.report['status'] + ' ' + str(self.output))

    def spawn(self, cls, location, rotation=None, scale=None):
        transform = unreal.Transform(location=location, rotation=rotation or unreal.Rotator(),
                                     scale=scale or unreal.Vector(1, 1, 1))
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, 'Could not spawn ' + str(cls)
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        return actor

    def spawn_slime(self, location):
        actor = self.spawn(self.slime_class, location, unreal.Rotator(pitch=0, yaw=180, roll=0))
        self.fixture.append(actor)
        assert actor.get_actor_up_vector().z > .99, 'Slime was spawned upside down.'
        controller = actor.get_controller()
        assert controller, 'Slime did not acquire its normal AI controller.'
        controller.stop_movement()
        controller.set_actor_tick_enabled(False)
        self.controllers.append(controller)
        actor.cancel_slime_attack()
        movement = actor.get_component_by_class(unreal.CharacterMovementComponent)
        movement.stop_movement_immediately()
        movement.disable_movement()  # Keep exact 3D boundary fixtures stationary.
        profile = actor.get_slime_profile()
        assert profile.get_editor_property('enable_fusion'), 'Authored Slime profile disables fusion.'
        assert abs(profile.get_editor_property('fusion_radius') - 100.) < .001, 'This boundary test requires the authored 100 cm radius.'
        widget = unreal.get_default_object(unreal.WidgetLibrary).call_method(
            'Create', args=(self.world, unreal.AscendAbilitySystemWidget.static_class(), self.pc))
        assert widget.initialize_ability_system_widget(unreal.AbilitySystemLibrary.get_ability_system_component(actor))
        self.widgets[actor.get_path_name()] = widget
        return actor

    def alive(self):
        return [actor for actor in self.fixture if valid(actor) and not actor.is_dead()]

    def health(self, actor):
        widget = self.widgets[actor.get_path_name()]
        return widget.get_current_health(), widget.get_max_health()

    def mass(self, actor):
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        particles = sim.get_simulation_particle_count()
        scale = sim.get_editor_property('sim_scale')
        health, maximum = self.health(actor)
        return {'actor': actor.get_path_name(), 'health': health, 'max_health': maximum,
                'particles': particles, 'sim_scale': scale, 'volume_mass': particles * scale ** 3,
                'volume_scale': sim.get_simulation_volume_scale(), 'body_scale': actor.get_fusion_body_scale()}

    def expected_sum(self, actors):
        rows = [self.mass(actor) for actor in actors]
        return {'contributors': rows, **{key: sum(row[key] for row in rows)
                for key in ('health', 'max_health', 'particles', 'volume_mass')},
                'health_arithmetic': ' + '.join('%g' % row['health'] for row in rows) + ' = %g' % sum(row['health'] for row in rows),
                'max_health_arithmetic': ' + '.join('%g' % row['max_health'] for row in rows) + ' = %g' % sum(row['max_health'] for row in rows)}

    def assert_sum(self, actor, expected):
        result = self.mass(actor)
        for key in ('health', 'max_health'):
            assert abs(result[key] - expected[key]) < .02, '%s was not added exactly: %s' % (key, result)
        assert result['particles'] == expected['particles'], 'Fusion lost or duplicated particles.'
        assert math.isclose(result['volume_mass'], expected['volume_mass'], rel_tol=.0001), 'Fusion did not conserve particle world volume.'
        expected_scale = (expected['particles'] / self.initial_particles) ** (1. / 3.)
        assert abs(result['volume_scale'] - expected_scale) < .005, 'Merged volume scale is incorrect.'
        assert abs(result['body_scale'] - result['volume_scale']) < .005, 'Hurtbox body scale did not follow visual mass.'
        world_widget = actor.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
        assert isinstance(world_widget, unreal.AscendAbilitySystemWidget), 'Merged world health bar lost its GAS binding.'
        result['world_health_bar'] = {'health': world_widget.get_current_health(), 'max_health': world_widget.get_max_health()}
        assert abs(result['world_health_bar']['health'] - expected['health']) < .02, 'Visible health bar did not receive merged current HP.'
        assert abs(result['world_health_bar']['max_health'] - expected['max_health']) < .02, 'Visible health bar did not receive merged max HP.'
        return result

    def inspect(self, actor):
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        surface = actor.get_component_by_class(unreal.ProceduralMeshComponent)
        vertices, triangles, normals, uvs, tangents = unreal.ProceduralMeshLibrary.get_section_from_procedural_mesh(surface, 0)
        assert len(vertices) > 100 and len(triangles) > 300, 'Merged body has no actual reconstructed surface.'
        assert surface.get_material(0), 'Merged body lost its material.'
        origin, extent, radius = unreal.SystemLibrary.get_component_bounds(surface)
        lower = unreal.Vector(min(v.x for v in vertices), min(v.y for v in vertices), min(v.z for v in vertices))
        upper = unreal.Vector(max(v.x for v in vertices), max(v.y for v in vertices), max(v.z for v in vertices))
        mesh_center = unreal.MathLibrary.transform_location(surface.get_world_transform(), (lower + upper) * .5)
        location = actor.get_actor_location()
        body_scale = actor.get_fusion_body_scale()
        assert mesh_center.distance(location) < 250. * body_scale, 'Rendered surface detached from the merged actor.'
        hurtbox = actor.get_editor_property('slime_hurtbox')
        return {**self.mass(actor), 'time': self.now(), 'location': vector(location),
                'up_vector': vector(actor.get_actor_up_vector()), 'blobs': sim.get_blob_count(),
                'simulation_active': sim.is_active(), 'simulation_ticking': sim.is_component_tick_enabled(),
                'controlled_center': vector(sim.get_controlled_center_world()),
                'vertices': len(vertices), 'triangles': len(triangles) // 3,
                'vertex_min': vector(lower), 'vertex_max': vector(upper),
                'vertex_samples': [vector(vertices[index]) for index in range(0, len(vertices), max(1, len(vertices) // 24))][:24],
                'rendered_center': vector(mesh_center), 'bounds_origin': vector(origin),
                'bounds_extent': vector(extent), 'bounds_radius': radius,
                'surface_transform': surface.get_world_transform().export_text(),
                'hurtbox_radius': hurtbox.get_scaled_capsule_radius(),
                'hurtbox_half_height': hurtbox.get_scaled_capsule_half_height(),
                'hurtbox_collision': str(hurtbox.get_collision_enabled())}

    def capture(self, label, actors):
        actors = [actor for actor in actors if valid(actor)]
        assert actors, 'No actors to capture.'
        bounds = [unreal.SystemLibrary.get_component_bounds(actor.get_component_by_class(unreal.ProceduralMeshComponent)) for actor in actors]
        lower = unreal.Vector(*(min(getattr(origin, axis) - getattr(extent, axis) for origin, extent, _ in bounds) for axis in ('x', 'y', 'z')))
        upper = unreal.Vector(*(max(getattr(origin, axis) + getattr(extent, axis) for origin, extent, _ in bounds) for axis in ('x', 'y', 'z')))
        center = (lower + upper) * .5
        framing = max(110., (upper - lower).length() * .5)
        location = center + unreal.Vector(-2.4, -3.2, 1.8) * framing
        rotation = unreal.MathLibrary.find_look_at_rotation(location, center)
        if not valid(self.capture_actor):
            self.capture_actor = self.spawn(unreal.SceneCapture2D, location, rotation)
            self.capture_component = self.capture_actor.get_component_by_class(unreal.SceneCaptureComponent2D)
            self.render_target = unreal.RenderingLibrary.create_render_target2d(self.world, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            self.capture_component.set_editor_property('texture_target', self.render_target)
            self.capture_component.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
            self.capture_component.set_editor_property('capture_every_frame', False)
            self.capture_component.set_editor_property('capture_on_movement', False)
            self.capture_component.set_editor_property('fov_angle', 50.)
        self.capture_actor.set_actor_location(location, False, True)
        self.capture_actor.set_actor_rotation(rotation, True)
        self.capture_component.capture_scene()
        shot = self.shot_dir / ('SlimeFusion_' + label + '.png')
        unreal.RenderingLibrary.export_render_target(self.world, self.render_target, str(shot.parent), shot.name)
        self.report['screenshots'].append({'label': label, 'path': str(shot), 'time': self.now()})
        return str(shot)

    def clear_fixture(self):
        for actor in self.fixture + self.controllers:
            if valid(actor):
                actor.destroy_actor()
        self.fixture, self.controllers, self.widgets = [], [], {}

    def park_player(self):
        self.combat.cancel_attack()
        self.anim.montage_stop(0.)
        self.movement.stop_movement_immediately()
        self.movement.disable_movement()
        self.hero.set_actor_location(self.origin + unreal.Vector(0, 2400, self.hero_half_height + 2.), False, True)

    def new_row(self, name):
        self.row = {'name': name, 'passed': False}
        self.report['cases'].append(self.row)

    def begin_merge_wait(self, phase):
        self.row['expected'] = self.expected_sum(self.alive())
        self.merge_phase = phase
        self.transition('merge_wait')

    def record_settle(self):
        elapsed = self.now() - self.merged_at
        if self.settle_marks and elapsed >= self.settle_marks[0]:
            mark = self.settle_marks.pop(0)
            snapshot = self.inspect(self.target)
            snapshot['elapsed_after_merge'] = elapsed
            snapshot['screenshot'] = self.capture(self.row['name'] + '_settle_' + str(mark).replace('.', '_'), [self.target])
            self.row['settle'].append(snapshot)
        if self.settle_marks:
            return False
        blobs = self.target.get_component_by_class(unreal.SlimeSimulationComponent).get_blob_count()
        if elapsed < 5. and blobs != 1:
            self.row['multiple_blobs_at_three_seconds'] = blobs
            self.row['cohesion_extended_to_five_seconds'] = True
            self.settle_marks = [5.]
            return False
        assert blobs == 1, 'Actor fusion completed but the surface still has %d blobs after %.2f seconds.' % (blobs, elapsed)
        self.row['after'] = self.assert_sum(self.target, self.row['expected'])
        assert len(self.alive()) == 1, 'Donor reappeared after fusion.'
        self.row['settled_blob_count'] = self.target.get_component_by_class(unreal.SlimeSimulationComponent).get_blob_count()
        self.row['passed'] = True
        return True

    def prepare_attack(self):
        self.new_row('fused_body_actual_player_light')
        self.row.update(damage_window_opened=False, hit_react_seen=False, samples=[], montages=[])
        self.combat.cancel_attack()
        self.anim.montage_stop(0.)
        self.movement.stop_movement_immediately()
        self.hero.consume_movement_input_vector()
        position = self.target.get_actor_location()
        self.hero.set_actor_location(unreal.Vector(position.x - 120., position.y, self.origin.z + self.hero_half_height + 2.), False, True)
        self.hero.set_actor_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0), True)
        self.pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.target.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.until = self.now() + .7
        self.transition('attack_ready')

    def sample_attack(self):
        health, _ = self.health(self.target)
        sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
        window = self.combat.is_damage_window_open()
        reacting = self.target.is_hit_reacting()
        self.row['damage_window_opened'] |= window
        self.row['hit_react_seen'] |= reacting
        self.row['min_health'] = min(self.row['min_health'], health)
        active = self.anim.get_current_active_montage()
        if active and active.get_path_name() not in self.row['montages']:
            self.row['montages'].append(active.get_path_name())
        if self.now() >= self.next_sample or health != self.last_health:
            self.next_sample = self.now() + .03
            origin, extent, _ = unreal.SystemLibrary.get_component_bounds(self.target.get_component_by_class(unreal.ProceduralMeshComponent))
            self.row['samples'].append({'elapsed': self.now() - self.attack_started, 'health': health,
                'window': window, 'hit_react': reacting, 'hit_count': self.combat.get_hit_count(),
                'player': vector(self.hero.get_actor_location()), 'player_yaw': self.hero.get_actor_rotation().yaw,
                'control_yaw': self.pc.get_control_rotation().yaw,
                'target': vector(self.target.get_actor_location()), 'target_yaw': self.target.get_actor_rotation().yaw,
                'controlled_center': vector(sim.get_controlled_center_world()), 'bounds_origin': vector(origin),
                'bounds_extent': vector(extent), 'particles': sim.get_simulation_particle_count(), 'blobs': sim.get_blob_count()})
        if health < self.last_health and not self.row.get('impact_screenshot'):
            self.row['impact_screenshot'] = self.capture('real_light_impact', [self.target])
        self.last_health = health

    def motion_snapshot(self):
        sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
        movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
        bounds, extent, _ = unreal.SystemLibrary.get_component_bounds(self.target.get_component_by_class(unreal.ProceduralMeshComponent))
        location = self.target.get_actor_location()
        center = sim.get_controlled_center_world()
        hurtbox_radius = self.target.get_editor_property('slime_hurtbox').get_scaled_capsule_radius()
        return {'elapsed': self.now() - self.motion_started,
                'location': vector(location), 'controlled_center': vector(center),
                'body_xy_offset_cm': math.hypot(center.x - location.x, center.y - location.y),
                'surface_xy_offset_cm': math.hypot(bounds.x - location.x, bounds.y - location.y),
                'hurtbox_radius_cm': hurtbox_radius, 'allowed_body_xy_offset_cm': hurtbox_radius * .75,
                'bounds_origin': vector(bounds), 'bounds_extent': vector(extent),
                'surface_bottom_z': bounds.z - extent.z, 'surface_top_z': bounds.z + extent.z,
                'velocity': vector(self.target.get_velocity()),
                'airborne': movement.is_falling(), 'native_hop_airborne': self.target.is_slime_hop_airborne(),
                'windup': self.target.is_slime_hop_winding_up(),
                'particles': sim.get_simulation_particle_count(), 'blobs': sim.get_blob_count()}

    def begin_native_hops(self):
        self.park_player()
        self.new_row('fused_body_native_ai_hops_and_follow')
        self.row.update(before=self.inspect(self.target), samples=[], hops=[], windup_seen=False,
                        driver='AI sight -> AscendEnemyAIController -> UpdateSlimeHop',
                        max_body_xy_offset_cm=0., max_surface_xy_offset_cm=0.,
                        allowed_body_xy_offset_cm=self.target.get_editor_property('slime_hurtbox').get_scaled_capsule_radius() * .75)
        self.motion_start = self.target.get_actor_location()
        self.motion_started = self.now()
        self.current_hop = None
        self.was_airborne = False
        # Re-enable the real brain only for this case. At 900 cm the player is
        # inside authored sight range, and remains outside melee range after two
        # normal hops. Perception acquires the existing player-controlled pawn.
        self.hero.set_actor_location(unreal.Vector(self.motion_start.x + 900., self.motion_start.y,
                                                  self.origin.z + self.hero_half_height + 2.), False, True)
        self.row['player_target'] = vector(self.hero.get_actor_location())
        self.motion_controller = self.target.get_controller()
        assert valid(self.motion_controller), 'Merged Slime lost its original AI controller.'
        self.target.cancel_slime_attack()
        self.target.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        # Let the expensive preceding mesh inspection/capture finish and settle
        # the movement floor before the real AI can queue its first takeoff.
        self.motion_controller.set_actor_tick_enabled(False)
        self.until = self.now() + .5
        self.motion_not_before_wall = time.monotonic() + .3
        self.transition('motion_ready', 30.)

    def sample_native_hops(self):
        sample = self.motion_snapshot()
        sample['frame_dt'] = self.now() - self.last_motion_sample_at
        self.last_motion_sample_at = self.now()
        self.row['windup_seen'] |= sample['windup']
        sample['actor_delta_z'] = sample['location'][2] - self.ground_reference['location'][2]
        sample['center_delta_z'] = sample['controlled_center'][2] - self.ground_reference['controlled_center'][2]
        sample['surface_center_delta_z'] = sample['bounds_origin'][2] - self.ground_reference['bounds_origin'][2]
        sample['surface_bottom_delta_z'] = sample['surface_bottom_z'] - self.ground_reference['surface_bottom_z']
        sample['surface_top_delta_z'] = sample['surface_top_z'] - self.ground_reference['surface_top_z']
        if sample['airborne'] and not self.was_airborne:
            assert sample['native_hop_airborne'], 'An external launch/fall entered the native AI hop test.'
            self.current_hop = {'number': len(self.row['hops']) + 1, 'before': self.ground_reference,
                                'samples': [], 'native_hop_seen': False}
            self.row['hops'].append(self.current_hop)
        if self.current_hop:
            hop = self.current_hop
            sample['hop'] = hop['number']
            hop['samples'].append(sample)
            hop['native_hop_seen'] |= sample['native_hop_airborne']
            # A single first-hop capture near the apex is sufficient visual
            # evidence. The entire second hop remains free of export stalls;
            # airborne sampling only reads native component bounds and centers.
            if (hop['number'] == 1 and sample['airborne'] and sample['actor_delta_z'] > 25.
                    and sample['velocity'][2] <= 40. and not hop.get('air_screenshot')):
                hop['air_surface'] = sample.copy()
                hop['air_screenshot'] = self.capture('fused_ai_hop_1_apex', [self.target])
            if not sample['airborne'] and self.was_airborne:
                airborne = [entry for entry in hop['samples'] if entry['airborne']]
                for key in ('actor_delta_z', 'center_delta_z', 'surface_center_delta_z',
                            'surface_bottom_delta_z', 'surface_top_delta_z'):
                    hop['peak_' + key] = max(entry[key] for entry in airborne)
                for key in ('body_xy_offset_cm', 'surface_xy_offset_cm'):
                    hop['max_' + key] = max(entry[key] for entry in hop['samples'])
                hop['landed_surface'] = sample.copy()
                hop['completed'] = True
                self.current_hop = None
        self.row['samples'].append(sample)
        for key in ('body_xy_offset_cm', 'surface_xy_offset_cm'):
            if sample[key] > self.row['max_' + key]:
                self.row['max_' + key] = sample[key]
                self.row['max_' + key + '_sample'] = sample.copy()
        self.was_airborne = sample['airborne']
        if not sample['airborne'] and not sample['windup'] and self.current_hop is None:
            self.ground_reference = sample.copy()
        if len(self.row['hops']) < 2 or not self.row['hops'][-1].get('completed'):
            return False
        self.motion_controller.set_actor_tick_enabled(False)
        self.motion_controller.stop_movement()
        self.target.cancel_slime_attack()
        self.row['after'] = self.inspect(self.target)
        self.row['landed_screenshot'] = self.capture('fused_ai_two_hops_landed', [self.target])
        assert self.row['windup_seen'], 'AI never entered its authored hop windup.'
        for hop in self.row['hops']:
            assert hop['native_hop_seen'], 'Missing native airborne-hop state.'
            assert hop['peak_actor_delta_z'] > 20., 'Native hop did not lift the capsule.'
            assert hop['peak_center_delta_z'] > 10., 'Merged soft body stayed on the floor during native AI hop %d.' % hop['number']
        # The body must remain centered inside its actual damage-query capsule.
        # Merely moving upward is insufficient if the rendered Slime runs ahead
        # and players can swing through its visible body without hitting it.
        allowed_offset = self.row['allowed_body_xy_offset_cm']
        assert self.row['max_body_xy_offset_cm'] <= allowed_offset, (
            'Merged body/capsule horizontal offset %.2f cm exceeds %.2f cm (75%% of hurtbox radius).'
            % (self.row['max_body_xy_offset_cm'], allowed_offset))
        assert self.row['max_surface_xy_offset_cm'] <= allowed_offset, (
            'Visible surface/capsule horizontal offset %.2f cm exceeds %.2f cm (75%% of hurtbox radius).'
            % (self.row['max_surface_xy_offset_cm'], allowed_offset))
        location = self.target.get_actor_location()
        assert math.hypot(location.x - self.motion_start.x, location.y - self.motion_start.y) > 30., 'Merged body did not follow its target horizontally.'
        assert self.row['after']['particles'] == self.row['before']['particles'], 'Native hopping lost merged particles.'
        self.row['passed'] = True
        self.park_player()
        return True

    def startup(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        if not self.hero:
            return
        # Isolate the actual pawn immediately: waiting in the authored level lets
        # its enemies kill the player before the QA platform is ready.
        self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        self.movement.disable_movement()
        self.hero.set_actor_location(unreal.Vector(10000, 12400, 10100), False, True)
        assert not self.hero.is_dead(), 'Player died before the isolated fixture started.'
        self.pc.set_ignore_move_input(True)
        self.pc.set_ignore_look_input(True)
        self.pc.disable_input(self.pc)
        self.hero.disable_input(self.pc)
        self.pc.set_actor_tick_enabled(False)  # Stop mouse aiming; retain character/root-motion ticks.
        self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
        assert self.combat and self.combat.profile and self.combat.profile.light_attacks, 'Current player needs its authored melee profile.'
        self.mesh = self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        self.mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        self.mesh.set_editor_property('enable_update_rate_optimizations', False)
        self.anim = self.mesh.get_anim_instance()
        if not self.anim:
            return
        self.origin = unreal.Vector(10000, 10000, 10000)
        self.hero_half_height = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        floor = self.spawn(unreal.StaticMeshActor, self.origin - unreal.Vector(0, 0, 50), scale=unreal.Vector(60, 60, 1))
        mesh = floor.get_component_by_class(unreal.StaticMeshComponent)
        mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert mesh.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
        mesh.set_collision_profile_name('BlockAll')
        self.spawn(unreal.DirectionalLight, self.origin + unreal.Vector(0, 0, 700), unreal.Rotator(pitch=-50, yaw=-30, roll=0))
        self.spawn(unreal.SkyLight, self.origin + unreal.Vector(0, 0, 600))
        self.slime_class = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
        assert self.slime_class, 'BP_Slime is missing.'
        self.slime_half_height = unreal.get_default_object(self.slime_class).get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        self.base = self.origin + unreal.Vector(0, 0, self.slime_half_height + 2.)
        self.report.update(player=self.hero.get_path_name(), melee_profile=self.combat.profile.get_path_name(),
                           light_montage=self.combat.profile.light_attacks[0].montage.get_path_name(),
                           blade_length=self.combat.profile.blade_length, hit_half_width=self.combat.profile.hit_half_width,
                           player_half_height=self.hero_half_height, slime_half_height=self.slime_half_height)
        self.park_player()
        self.a = self.spawn_slime(self.base)
        self.b = self.spawn_slime(self.base + unreal.Vector(0, 101, 0))
        self.initial_particles = self.mass(self.a)['particles']
        assert self.initial_particles > 0, 'Visual simulation was not initialized.'
        self.new_row('distance_101_no_fusion')
        self.row['before'] = self.expected_sum(self.alive())
        self.until = self.now() + .8
        self.transition('boundary_101')

    def tick(self, dt):
        if self.closed:
            return
        try:
            assert time.monotonic() < self.deadline, 'Overall fusion verification timed out.'
            assert time.monotonic() < self.phase_deadline, 'Fusion phase timed out: ' + self.phase
            if self.phase == 'startup':
                self.startup()
            elif self.phase == 'boundary_101':
                assert len(self.alive()) == 2, 'Actors fused outside the 100 cm radius.'
                if self.now() < self.until:
                    return
                distance = self.a.get_actor_location().distance(self.b.get_actor_location())
                assert abs(distance - 101.) < .01, '101 cm fixture drifted.'
                self.row.update(distance_cm=distance, after=[self.inspect(actor) for actor in self.alive()], passed=True)
                self.row['screenshot'] = self.capture('distance_101', self.alive())
                self.new_row('distance_100_fuses_two')
                self.b.set_actor_location(self.a.get_actor_location() + unreal.Vector(0, 100, 0), False, True)
                self.row['distance_cm'] = self.a.get_actor_location().distance(self.b.get_actor_location())
                assert abs(self.row['distance_cm'] - 100.) < .001
                self.row['before_surface'] = [self.inspect(actor) for actor in self.alive()]
                self.row['screenshot_before'] = self.capture('distance_100_before', self.alive())
                self.begin_merge_wait('pair')
            elif self.phase == 'merge_wait':
                living = self.alive()
                assert living, 'Every participant died or vanished during fusion.'
                if len(living) != 1:
                    return
                self.target = living[0]
                self.row['immediate'] = self.assert_sum(self.target, self.row['expected'])
                self.merged_at = self.now()
                self.row['immediate_surface'] = self.inspect(self.target)
                self.row['screenshot_immediate'] = self.capture(self.row['name'] + '_immediate', [self.target])
                self.row['settle'] = []
                self.settle_marks = [.25, 1., 3.]
                self.transition('merge_settle', 60.)
            elif self.phase == 'merge_settle':
                if not self.record_settle():
                    return
                if self.merge_phase == 'pair':
                    self.prepare_attack()
                elif self.merge_phase == 'wounded_chain':
                    self.begin_native_hops()
                else:
                    assert all(row['passed'] for row in self.report['cases'])
                    for shot in self.report['screenshots']:
                        assert Path(shot['path']).is_file() and Path(shot['path']).stat().st_size > 100, 'SceneCapture export is missing: ' + shot['path']
                        assert Path(shot['path']).stat().st_mtime >= self.started_wall_time - 1., 'SceneCapture export is stale: ' + shot['path']
                    self.report['status'] = 'passed'
                    self.close()
            elif self.phase == 'attack_ready':
                if self.now() < self.until or self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                target_movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
                if target_movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                assert self.target.get_actor_up_vector().z > .99
                player_feet = self.hero.get_actor_location().z - self.hero_half_height
                target_feet = self.target.get_actor_location().z - self.slime_half_height
                assert abs(player_feet - target_feet) < 5., 'Player and target stand on different floors.'
                self.hero.set_actor_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0), True)
                self.pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0))
                self.row['before'] = self.inspect(self.target)
                self.row['health_before'] = self.health(self.target)[0]
                self.row['min_health'] = self.row['health_before']
                self.row.update(player_feet=player_feet, target_feet=target_feet,
                                player_yaw_before=self.hero.get_actor_rotation().yaw)
                self.last_health = self.row['health_before']
                self.next_sample = 0.
                self.attack_started = self.now()
                assert self.combat.request_attack(False), 'The real player rejected the light attack.'
                self.transition('attack')
            elif self.phase == 'attack':
                self.sample_attack()
                if self.combat.is_attacking():
                    return
                assert not self.combat.is_damage_window_open(), 'Damage window survived montage completion.'
                self.until = self.now() + .3
                self.transition('attack_finish')
            elif self.phase == 'attack_finish':
                self.sample_attack()
                if self.now() < self.until:
                    return
                self.row['after'] = self.inspect(self.target)
                self.row['health_after'] = self.health(self.target)[0]
                self.row['damage'] = self.row['health_before'] - self.row['min_health']
                assert self.row['damage_window_opened'] and self.row['damage'] > .01, 'Actual montage/notifies/sweep did not hurt the fused Slime.'
                assert self.row['hit_react_seen'], 'Fused Slime never reacted to the actual hit.'
                assert not self.target.is_dead(), 'One test light attack killed the fused fixture.'
                assert self.row['after']['particles'] == self.row['before']['particles'], 'Taking a hit lost fusion particles.'
                assert self.row['after']['simulation_active'] and self.row['after']['simulation_ticking'], 'Taking a hit stopped the merged simulation.'
                extents = [sample['bounds_extent'] for sample in self.row['samples']]
                centers = [sample['controlled_center'] for sample in self.row['samples']]
                self.row['bounds_variation_cm'] = max(max(p[axis] for p in extents) - min(p[axis] for p in extents) for axis in range(3))
                self.row['body_motion_cm'] = max(max(p[axis] for p in centers) - min(p[axis] for p in centers) for axis in range(3))
                assert max(self.row['bounds_variation_cm'], self.row['body_motion_cm']) > .1, 'Hit body remained physically static.'
                self.row['passed'] = True
                self.park_player()
                self.target.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
                self.new_row('wounded_two_plus_third_chain')
                third = self.spawn_slime(self.target.get_actor_location() + unreal.Vector(0, 80, 0))
                self.row['third_actor'] = third.get_path_name()
                self.begin_merge_wait('wounded_chain')
                assert self.row['expected']['health'] < self.row['expected']['max_health'], 'Wounded HP summation fixture was accidentally healed.'
            elif self.phase == 'motion_ready':
                movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
                if (self.now() < self.until or time.monotonic() < self.motion_not_before_wall
                        or movement.movement_mode != unreal.MovementMode.MOVE_WALKING):
                    return
                self.motion_started = self.now()
                self.last_motion_sample_at = self.now()
                self.ground_reference = self.motion_snapshot()
                self.row['ready_surface'] = self.ground_reference.copy()
                self.motion_controller.set_actor_tick_enabled(True)
                self.transition('motion', 60.)
            elif self.phase == 'motion':
                if not self.sample_native_hops():
                    return
                self.clear_fixture()
                self.new_row('vertical_150_no_fusion')
                self.a = self.spawn_slime(self.base)
                self.b = self.spawn_slime(self.base + unreal.Vector(0, 0, 150))
                self.row['before'] = self.expected_sum(self.alive())
                self.until = self.now() + .8
                self.transition('vertical')
            elif self.phase == 'vertical':
                assert len(self.alive()) == 2, 'Vertical separation was ignored by fusion.'
                if self.now() < self.until:
                    return
                distance = self.a.get_actor_location().distance(self.b.get_actor_location())
                assert abs(distance - 150.) < .01, 'Vertical fixture drifted.'
                self.row.update(distance_cm=distance, after=[self.inspect(actor) for actor in self.alive()], passed=True)
                self.row['screenshot'] = self.capture('vertical_150', self.alive())
                self.clear_fixture()
                self.new_row('dead_body_excluded')
                self.corpse = self.spawn_slime(self.base)
                self.live = self.spawn_slime(self.base + unreal.Vector(0, 80, 0))
                self.row['live_before'] = self.mass(self.live)
                self.corpse.die()  # Only this negative fixture uses Die; combat above uses the real weapon.
                assert self.corpse.is_dead()
                hurtbox = self.corpse.get_editor_property('slime_hurtbox')
                assert hurtbox.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
                profile = self.corpse.get_slime_profile()
                self.until = self.now() + max(0., profile.death_impact_duration) + .2
                self.transition('dead_settle')
            elif self.phase == 'dead_settle':
                assert valid(self.corpse) and valid(self.live), 'Dead fixture was consumed before the exclusion check.'
                if self.now() < self.until:
                    return
                sim = self.corpse.get_component_by_class(unreal.SlimeSimulationComponent)
                assert not sim.is_component_tick_enabled(), 'Dead body continued simulating beyond its settling interval.'
                assert not self.live.try_fuse_with(self.corpse) and not self.corpse.try_fuse_with(self.live), 'Explicit fusion accepted a dead participant.'
                self.row.update(corpse_simulation_stopped=True, distance_cm=self.live.get_actor_location().distance(self.corpse.get_actor_location()))
                self.until = self.now() + .4
                self.transition('dead_excluded')
            elif self.phase == 'dead_excluded':
                assert valid(self.corpse) and valid(self.live), 'A dead participant was absorbed.'
                if self.now() < self.until:
                    return
                after = self.mass(self.live)
                for key in ('health', 'max_health', 'particles', 'volume_mass'):
                    assert math.isclose(after[key], self.row['live_before'][key], abs_tol=.001), 'Dead participant contributed ' + key
                self.row.update(live_after=after, passed=True)
                self.row['screenshot'] = self.capture('dead_excluded', [self.corpse, self.live])
                self.clear_fixture()
                self.new_row('three_simultaneous_no_duplicate_hp')
                self.spawn_slime(self.base)
                self.spawn_slime(self.base + unreal.Vector(80, 0, 0))
                self.spawn_slime(self.base + unreal.Vector(40, math.sqrt(80. ** 2 - 40. ** 2), 0))
                self.begin_merge_wait('simultaneous_three')
        except Exception:
            self.close(traceback.format_exc())


previous = getattr(unreal, '_slime_fusion_check', None)
assert previous is None or previous.closed, 'A Slime fusion check is already running.'
unreal._slime_fusion_check = SlimeFusionCheck()
