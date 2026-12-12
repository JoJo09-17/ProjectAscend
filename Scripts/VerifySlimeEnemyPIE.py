"""Exercise the migrated soft body in a temporary PIE world; no level assets are changed."""
import json
import time
import traceback
from pathlib import Path

import unreal


class SlimePIECheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.stage = 0
        self.next = time.monotonic()
        self.deadline = time.monotonic() + 120
        self.report = {'status': 'running'}
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimeEnemyPIE.json')
        self.capture = Path(unreal.Paths.project_saved_dir(), 'Screenshots/WindowsEditor/SlimeEnemy.png').resolve()
        self.output.write_text(json.dumps(self.report), encoding='utf-8')
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def spawn(self, cls, location, rotation=unreal.Rotator(), scale=unreal.Vector(1, 1, 1)):
        transform = unreal.Transform(location=location, rotation=rotation, scale=scale)
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, 'Failed to spawn ' + str(cls)
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        return actor

    def inspect(self, actor):
        sim = actor.get_component_by_class(unreal.SlimeSimulationComponent)
        surface = actor.get_component_by_class(unreal.ProceduralMeshComponent)
        vertices, triangles, normals, uvs, tangents = unreal.ProceduralMeshLibrary.get_section_from_procedural_mesh(surface, 0)
        center = sim.get_controlled_center_world()
        location = actor.get_actor_location()
        assert len(vertices) > 100 and len(triangles) > 300, 'No reconstructed slime surface'
        assert surface.get_material(0), 'No slime material'
        assert abs(center.x - location.x) < 200 and abs(center.y - location.y) < 200, 'Surface detached from capsule'
        assert abs(center.z - location.z) < 200, 'Surface at incorrect ground height'
        mesh_center = unreal.Vector(
            (min(v.x for v in vertices) + max(v.x for v in vertices)) * .5,
            (min(v.y for v in vertices) + max(v.y for v in vertices)) * .5,
            (min(v.z for v in vertices) + max(v.z for v in vertices)) * .5)
        rendered_center = unreal.MathLibrary.transform_location(surface.get_world_transform(), mesh_center)
        assert abs(rendered_center.x - location.x) < 200 and abs(rendered_center.y - location.y) < 200, 'Rendered vertices have an extra owner transform'
        assert abs(rendered_center.z - location.z) < 200, 'Rendered vertices have incorrect height'
        return {'vertices': len(vertices), 'triangles': len(triangles) // 3,
                'center': [center.x, center.y, center.z], 'location': [location.x, location.y, location.z],
                'blobs': sim.get_blob_count(), 'material': surface.get_material(0).get_path_name()}

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        unreal.log('SLIME_PIE_COMPLETE ' + self.report['status'] + ' ' + str(self.output))

    def tick(self, dt):
        try:
            if self.stage == 4 and unreal.SystemLibrary.is_valid(self.slime):
                movement = self.slime.get_component_by_class(unreal.CharacterMovementComponent)
                location = self.slime.get_actor_location()
                velocity = self.slime.get_velocity()
                _, extent, _ = unreal.SystemLibrary.get_component_bounds(self.slime.get_component_by_class(unreal.ProceduralMeshComponent))
                if not movement.is_falling():
                    self.air_capture_ready = True
                if movement.is_falling() and location.z > self.chase_start.z + 45 and getattr(self, 'air_capture_ready', True):
                    self.air_capture_ready = False
                    camera_location = location + unreal.Vector(-220, -300, 70)
                    camera_rotation = unreal.MathLibrary.find_look_at_rotation(camera_location, location)
                    capture = self.spawn(unreal.SceneCapture2D, camera_location, camera_rotation)
                    component = capture.get_component_by_class(unreal.SceneCaptureComponent2D)
                    target = unreal.RenderingLibrary.create_render_target2d(self.world, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8)
                    component.set_editor_property('texture_target', target)
                    component.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
                    component.set_editor_property('capture_every_frame', False)
                    component.set_editor_property('capture_on_movement', False)
                    component.capture_scene()
                    captures = self.report.setdefault('air_screenshots', [])
                    shot = Path(unreal.Paths.project_saved_dir(), 'Screenshots/WindowsEditor/SlimeHopAir%d.png' % (len(captures) + 1)).resolve()
                    unreal.RenderingLibrary.export_render_target(self.world, target, str(shot.parent), shot.name)
                    self.report['air_screenshot'] = str(shot)
                    captures.append(str(shot))
                samples = self.report.setdefault('hop_samples', [])
                samples.append({'time': unreal.GameplayStatics.get_time_seconds(self.world),
                                'height': extent.z * 2, 'width': max(extent.x, extent.y) * 2, 'z': location.z, 'body_z': self.slime.get_component_by_class(unreal.SlimeSimulationComponent).get_controlled_center_world().z, 'speed_xy': (velocity.x ** 2 + velocity.y ** 2) ** .5,
                                'airborne': movement.is_falling(), 'windup': self.slime.is_slime_hop_winding_up()})
            if time.monotonic() < self.next:
                return
            self.next = time.monotonic() + 1
            assert time.monotonic() < self.deadline, 'PIE verification timed out'
            if self.stage == 0:
                self.world = self.editor.get_game_world()
                if not self.world:
                    return
                self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
                if not self.pc:
                    return
                self.player = self.pc.get_controlled_pawn()
                assert self.player, 'The project game mode did not create a player'
                self.player.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
                self.player.set_actor_location(unreal.Vector(10000, 14000, 10100), False, True)
                assert not self.player.is_dead(), 'Player died before the isolated fixture could start'
                self.player_widget = unreal.get_default_object(unreal.WidgetLibrary).call_method(
                    'Create', args=(self.world, unreal.AscendAbilitySystemWidget.static_class(), self.pc))
                assert self.player_widget.initialize_ability_system_widget(
                    unreal.AbilitySystemLibrary.get_ability_system_component(self.player))
                origin = unreal.Vector(10000, 10000, 10000)
                floor = self.spawn(unreal.StaticMeshActor, origin - unreal.Vector(0, 0, 50), scale=unreal.Vector(30, 30, 1))
                floor_mesh = floor.get_component_by_class(unreal.StaticMeshComponent)
                floor_mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
                floor_mesh.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
                floor_mesh.set_collision_profile_name('BlockAll')
                self.spawn(unreal.DirectionalLight, origin + unreal.Vector(0, 0, 700), unreal.Rotator(-50, -30, 0))
                self.spawn(unreal.SkyLight, origin + unreal.Vector(0, 0, 600))
                cls = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
                assert cls, 'BP_Slime has not been created'
                self.slime = self.spawn(cls, origin + unreal.Vector(0, 0, 65))
                self.other = self.spawn(cls, origin + unreal.Vector(350, 0, 65))
                if self.pc:
                    camera_location = origin + unreal.Vector(-320, -460, 260)
                    camera_rotation = unreal.MathLibrary.find_look_at_rotation(camera_location, origin + unreal.Vector(120, 0, 30))
                    camera = self.spawn(unreal.CameraActor, camera_location, camera_rotation)
                    self.pc.set_view_target_with_blend(camera, 0)
                self.stage = 1
                self.next = time.monotonic() + 4
            elif self.stage == 1:
                self.report['initial'] = self.inspect(self.slime)
                self.report['second_instance'] = self.inspect(self.other)
                assert self.slime.get_controller(), 'Slime did not acquire its AI controller'
                self.report['controller'] = self.slime.get_controller().get_class().get_name()
                health_bar = self.slime.get_component_by_class(unreal.WidgetComponent)
                widget = health_bar.get_user_widget_object()
                assert isinstance(widget, unreal.AscendAbilitySystemWidget), 'Health bar was not initialized'
                expected_health = self.slime.get_slime_profile().get_editor_property('max_health')
                assert widget.get_current_health() == expected_health and widget.get_max_health() == expected_health
                self.report['health'] = widget.get_current_health()
                self.capture_time = time.time()
                self.capture_started = time.monotonic()
                unreal.SystemLibrary.execute_console_command(self.world, 'Shot filename="' + str(self.capture) + '" -nosuffix', self.pc)
                self.stage = 2
                self.next = time.monotonic() + 2
            elif self.stage == 2:
                if not self.capture.exists() or self.capture.stat().st_mtime < self.capture_time:
                    assert time.monotonic() - self.capture_started < 40, 'Screenshot was not captured'
                    return
                self.report['screenshot'] = str(self.capture)
                self.slime.set_actor_location(self.slime.get_actor_location() + unreal.Vector(100, 0, 0), False, True)
                self.stage = 3
                self.next = time.monotonic() + 4
            elif self.stage == 3:
                self.report['moved'] = self.inspect(self.slime)
                assert self.report['moved']['center'][0] > self.report['initial']['center'][0] + 20, 'Soft body did not follow its owner'
                self.other.get_controller().set_actor_tick_enabled(False)
                self.chase_start = self.slime.get_actor_location()
                # Keep the second test capsule out of this approach corridor.
                self.player.set_actor_location(self.chase_start + unreal.Vector(0, 500, 54), False, True)
                self.report['player_health_before'] = self.player_widget.get_current_health()
                assert self.report['player_health_before'] > 0, 'Chase requires a living target'
                self.chase_started = time.monotonic()
                self.stage = 4
                self.next = time.monotonic() + 2
            elif self.stage == 4:
                health = self.player_widget.get_current_health()
                self.report['chase_state'] = {
                    'slime': str(self.slime.get_actor_location()),
                    'player': str(self.player.get_actor_location()),
                    'velocity': str(self.slime.get_velocity()),
                    'focus': str(self.slime.get_controller().get_focus_actor()),
                    'attacking': self.slime.is_slime_attacking(),
                }
                if health >= self.report['player_health_before']:
                    assert time.monotonic() - self.chase_started < 30, 'Slime did not chase and damage the player'
                    return
                self.report['player_health_after'] = health
                self.report['chase_distance'] = self.slime.get_actor_location().distance(self.chase_start)
                assert self.report['chase_distance'] > 150, 'Slime damaged the player without approaching'
                samples = self.report['hop_samples']
                assert any(s['airborne'] and s['z'] > self.chase_start.z + 20 for s in samples), 'Pursuit never jumped off the floor'
                assert any(not s['airborne'] and s['speed_xy'] < 1 for s in samples), 'Pursuit never pauses on the floor'
                assert any(s['windup'] for s in samples), 'Hop windup was never observed'
                assert max(s['body_z'] for s in samples) > self.report['moved']['center'][2] + 20, 'Soft body stayed on the ground while capsule hopped'
                self.report['hop_movement_verified'] = True
                self.report['chase_and_attack'] = True
                self.slime.die()
                self.dead_name = self.slime.get_path_name()
                death_started_at = unreal.GameplayStatics.get_time_seconds(self.world)
                death_profile = self.slime.get_slime_profile()
                death_impact_duration = max(0., death_profile.get_editor_property('death_impact_duration'))
                self.simulation_stop_check_at = death_started_at + death_impact_duration + .15
                self.death_finished_at = (death_started_at
                                          + max(death_profile.get_editor_property('death_lifetime'), death_impact_duration + .1) + .25)
                assert self.slime.is_dead(), 'Death was not propagated'
                capsule = self.slime.get_component_by_class(unreal.CapsuleComponent)
                hurtbox = self.slime.get_editor_property('slime_hurtbox')
                assert capsule.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION, 'Death did not immediately disable capsule collision'
                assert hurtbox.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION, 'Death did not immediately disable hurtbox collision'
                self.report.update(death_disables_collision_immediately=True,
                                   death_impact_duration=death_impact_duration,
                                   simulation_stop_check_at=self.simulation_stop_check_at)
                self.report['independent_survivor'] = self.inspect(self.other)
                assert not self.other.is_dead(), 'Death leaked into another instance'
                self.stage = 5
                self.next = time.monotonic() + .05
            elif self.stage == 5:
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.simulation_stop_check_at:
                    self.next = time.monotonic() + .05
                    return
                assert unreal.SystemLibrary.is_valid(self.slime), 'Corpse was removed before its settling simulation could be checked'
                sim = self.slime.get_component_by_class(unreal.SlimeSimulationComponent)
                assert not sim.is_component_tick_enabled(), 'Corpse still simulates after the death-impact settling interval'
                self.report['death_stops_simulation'] = True
                self.report['simulation_stop_checked_at'] = unreal.GameplayStatics.get_time_seconds(self.world)
                self.stage = 6
                self.next = time.monotonic() + .25
            else:
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.death_finished_at:
                    return
                living = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSlimeCharacter)
                assert not any(actor.get_path_name() == self.dead_name for actor in living), 'Dead slime was not cleaned up'
                assert self.other in living, 'Independent slime was unexpectedly removed'
                self.report['status'] = 'passed'
                self.close()
        except Exception:
            self.report['status'] = 'failed'
            self.report['error'] = traceback.format_exc()
            self.close()


unreal._slime_pie_check = SlimePIECheck()
