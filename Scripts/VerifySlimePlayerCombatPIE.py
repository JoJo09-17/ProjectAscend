"""Exercise actual player montages/notifies/sweeps against grounded Slimes in PIE.

Uses the currently configured player and its existing combat profile. No direct
damage, attack-range edits, asset saves or editor-level changes are performed.
Run through Scripts/RunEditorPython.py; the owned PIE session ends on completion.
"""
import json
import time
import traceback
from pathlib import Path

import unreal


def vector(value):
    return [round(value.x, 3), round(value.y, 3), round(value.z, 3)]


class SlimePlayerCombatCheck:
    CASES = (
        ('light_front_120', 120., False, True),
        ('light_front_155', 155., False, True),
        ('heavy_front_120', 120., True, True),
        ('heavy_front_155', 155., True, True),
        ('light_far_500', 500., False, False),
        ('light_behind_250', -250., False, False),
        ('light_kill', 120., False, True),
        ('light_cancel_windup', 120., False, False),
    )

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 180.
        self.phase_deadline = time.monotonic() + 35.
        self.report = {'status': 'running', 'driver': 'AscendMeleeCombatComponent.request_attack',
                       'magnet_dash': False, 'cases': []}
        self.output = Path(unreal.Paths.project_saved_dir(), 'SlimePlayerCombatPIE.json')
        self.target = None
        self.case_index = -1
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def transition(self, phase, timeout=15.):
        self.phase = phase
        self.phase_deadline = time.monotonic() + timeout

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        if error:
            self.report.update(status='failed', error=error)
        self.report['last_phase'] = self.phase
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SLIME_PLAYER_COMBAT_PIE ' + json.dumps(self.report))

    def spawn(self, cls, location, rotation=None, scale=None):
        transform = unreal.Transform(location=location,
                                     rotation=rotation or unreal.Rotator(),
                                     scale=scale or unreal.Vector(1, 1, 1))
        statics = unreal.get_default_object(unreal.GameplayStatics)
        actor = statics.call_method('BeginDeferredActorSpawnFromClass', args=(
            self.world, cls, transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
            None, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        assert actor, str(cls)
        statics.call_method('FinishSpawningActor', args=(actor, transform, unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        return actor

    def reset_player(self):
        self.combat.cancel_attack()  # Resets combo indices to the first authored stage.
        self.anim.montage_stop(0.)
        self.movement.stop_movement_immediately()
        self.hero.consume_movement_input_vector()
        self.hero.set_actor_location(self.player_start, False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, 0, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, 0, 0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def begin_case(self):
        if self.target and unreal.SystemLibrary.is_valid(self.target):
            controller = self.target.get_controller()
            self.target.destroy_actor()
            if controller and unreal.SystemLibrary.is_valid(controller):
                controller.destroy_actor()
        self.target = None
        self.case_index += 1
        if self.case_index >= len(self.CASES):
            self.report['status'] = 'passed' if all(row['passed'] for row in self.report['cases']) else 'failed'
            self.close()
            return

        name, distance, heavy, expect_damage = self.CASES[self.case_index]
        self.reset_player()
        target_position = self.origin + unreal.Vector(distance, 0, self.slime_half_height + 2.)
        self.target = self.spawn(self.slime_class, target_position, unreal.Rotator(pitch=0, yaw=180, roll=0))
        controller = self.target.get_controller()
        assert controller, 'Slime has no controller to suspend for the sweep test.'
        controller.stop_movement()
        controller.set_actor_tick_enabled(False)
        self.target.cancel_slime_attack()
        self.target.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
        self.row = {'name': name, 'distance_cm': distance, 'heavy': heavy, 'expected_damage': expect_damage,
                    'damage_window_opened': False, 'hit_react_seen': False,
                    'max_hit_count': 0, 'montages': [], 'samples': []}
        self.report['cases'].append(self.row)
        self.settle_until = unreal.GameplayStatics.get_time_seconds(self.world) + .7
        self.transition('settle', 15.)

    def blade_sample(self):
        profile = self.combat.profile
        attachment = profile.weapon_attachments[0] if profile.weapon_attachments else None
        weapon = next((component for component in self.hero.get_components_by_class(unreal.SceneComponent)
                       if component.get_attach_parent() == self.mesh
                       and attachment and component.get_attach_socket_name() == attachment.bone
                       and ((isinstance(component, unreal.StaticMeshComponent)
                             and component.get_editor_property('static_mesh') == attachment.static_mesh)
                            or (isinstance(component, unreal.SkeletalMeshComponent)
                                and component.get_editor_property('skeletal_mesh_asset') == attachment.skeletal_mesh))), None)
        if not weapon:
            return {'weapon_visual': None}
        weapon_transform = weapon.get_world_transform()
        # Exactly the GetBladeTransform equation: Weapon.TransformPosition(
        # BladeBaseOffset + BladeRotation.Quaternion().RotateVector(X)).
        blade_local = unreal.Transform(location=profile.blade_base_offset,
                                       rotation=profile.blade_rotation,
                                       scale=unreal.Vector(1, 1, 1))

        def world_point(distance):
            local = unreal.MathLibrary.transform_location(blade_local, unreal.Vector(distance, 0, 0))
            return vector(unreal.MathLibrary.transform_location(weapon_transform, local))

        return {'weapon_visual': weapon.get_name(),
                'hurtbox_center': vector(self.target.get_editor_property('slime_hurtbox').get_world_location()),
                'weapon_world_transform': weapon_transform.export_text(),
                'base': world_point(0.),
                'center': world_point(profile.blade_length * .5),
                'tip': world_point(profile.blade_length),
                'weapon_bone_world': vector(self.mesh.get_socket_location(profile.weapon_bone))}

    def sample(self):
        now = unreal.GameplayStatics.get_time_seconds(self.world)
        active = self.anim.get_current_active_montage()
        if active:
            name = active.get_path_name()
            if name not in self.row['montages']:
                self.row['montages'].append(name)
        window = self.combat.is_damage_window_open()
        self.row['damage_window_opened'] |= window
        if self.row['damage_window_opened']:
            self.row['max_hit_count'] = max(self.row['max_hit_count'], self.combat.get_hit_count())
        reacting = self.target.is_hit_reacting() if unreal.SystemLibrary.is_valid(self.target) else False
        self.row['hit_react_seen'] |= reacting
        health = self.widget.get_current_health()
        self.row['min_health'] = min(self.row.get('min_health', health), health)
        if now >= self.next_sample or health != self.last_health or window != self.last_window:
            self.next_sample = now + .03
            self.row['samples'].append({
                'elapsed': round(now - self.attack_started, 4), 'health': health,
                'window': window, 'hit_react': reacting,
                'hits': self.combat.get_hit_count(),
                'montage_position': self.anim.montage_get_position(active) if active else None,
                'player': vector(self.hero.get_actor_location()),
                'player_yaw': self.hero.get_actor_rotation().yaw,
                'control_yaw': self.pc.get_control_rotation().yaw,
                'target': vector(self.target.get_actor_location()) if unreal.SystemLibrary.is_valid(self.target) else None,
                'target_yaw': self.target.get_actor_rotation().yaw if unreal.SystemLibrary.is_valid(self.target) else None,
                'blade': self.blade_sample(),
            })
        self.last_health, self.last_window = health, window

    def sample_kill(self):
        self.sample()
        self.kill_window |= self.combat.is_damage_window_open()
        if unreal.SystemLibrary.is_valid(self.target) and self.target.is_dead():
            hurtbox = self.target.get_editor_property('slime_hurtbox')
            simulation = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
            if not self.row['death_seen']:
                now = unreal.GameplayStatics.get_time_seconds(self.world)
                duration = max(0., self.target.get_slime_profile().get_editor_property('death_impact_duration'))
                self.kill_stop_check_at = now + duration + .15
                self.row.update(death_observed_at=now, death_impact_duration=duration,
                                simulation_stop_check_at=self.kill_stop_check_at,
                                hurtbox_disabled_immediately=hurtbox.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION)
                assert self.row['hurtbox_disabled_immediately'], 'Death did not immediately disable the Slime hurtbox.'
            self.row.update(death_seen=True,
                            hurtbox_collision_after_death=str(hurtbox.get_collision_enabled()),
                            hurtbox_disabled_after_death=hurtbox.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION,
                            simulation_stopped_after_death=not simulation.is_component_tick_enabled())

    def finish_kill(self):
        if self.row.get('death_seen'):
            assert unreal.GameplayStatics.get_time_seconds(self.world) >= self.kill_stop_check_at, 'Death settling was checked too early.'
        self.row['health_after'] = self.widget.get_current_health()
        self.row['player_yaw_after'] = self.hero.get_actor_rotation().yaw
        self.row['damage'] = self.row['health_before'] - self.row['min_health']
        self.row['passed'] = (self.row.get('death_seen', False)
                              and self.row.get('hurtbox_disabled_after_death', False)
                              and self.row.get('simulation_stopped_after_death', False)
                              and self.row['health_after'] <= .01
                              and any(strike['damage_window_opened'] for strike in self.row['strikes']))
        if not self.row['passed']:
            self.row['failure'] = 'Six actual light swings did not kill Slime, or death left its hurtbox/simulation active.'
        self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        self.begin_case()

    def tick(self, dt):
        if self.closed:
            return
        try:
            assert time.monotonic() < self.deadline, 'Overall timeout.'
            assert time.monotonic() < self.phase_deadline, 'Phase timeout: ' + self.phase
            if self.phase == 'startup':
                self.world = self.editor.get_game_world()
                if not self.world:
                    return
                self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
                self.hero = self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:
                    return
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                assert self.combat and self.combat.profile, 'Current player has no melee profile.'
                profile = self.combat.profile
                assert profile.combat_style in (unreal.AscendCombatProfileStyle.SABER, unreal.AscendCombatProfileStyle.FIGHTER), 'Current player is not a melee profession.'
                assert profile.light_attacks and profile.heavy_attacks
                self.mesh = self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
                self.report['mesh_tick_before'] = {
                    'visibility_based_anim_tick_option': str(self.mesh.get_editor_property('visibility_based_anim_tick_option')),
                    'enable_update_rate_optimizations': self.mesh.get_editor_property('enable_update_rate_optimizations'),
                }
                # The QA platform is far from the camera while PC tick is paused.
                # Pose/bone refresh must continue for actual swept weapon movement.
                self.mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
                self.mesh.set_editor_property('enable_update_rate_optimizations', False)
                self.report['mesh_tick_during_qa'] = {
                    'visibility_based_anim_tick_option': str(self.mesh.get_editor_property('visibility_based_anim_tick_option')),
                    'enable_update_rate_optimizations': self.mesh.get_editor_property('enable_update_rate_optimizations'),
                }
                self.anim = self.mesh.get_anim_instance()
                if not self.anim:
                    return
                self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                self.pc.set_ignore_move_input(True)
                self.pc.set_ignore_look_input(True)
                self.pc.disable_input(self.pc)
                self.hero.disable_input(self.pc)
                # disable_input only stops input dispatch. The controller's Tick
                # still aims toward the mouse, so suspend that QA-only controller
                # tick while character movement, montage ticks and root motion run.
                self.pc.set_actor_tick_enabled(False)
                self.origin = unreal.Vector(10000, 10000, 10000)
                floor = self.spawn(unreal.StaticMeshActor, self.origin - unreal.Vector(0, 0, 50), scale=unreal.Vector(60, 60, 1))
                floor_mesh = floor.get_component_by_class(unreal.StaticMeshComponent)
                floor_mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
                assert floor_mesh.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
                floor_mesh.set_collision_profile_name('BlockAll')
                hero_capsule = self.hero.get_component_by_class(unreal.CapsuleComponent)
                self.player_start = self.origin + unreal.Vector(0, 0, hero_capsule.get_scaled_capsule_half_height() + 2.)
                self.slime_class = unreal.load_class(None, '/Game/Blueprints/AI/BP_Slime.BP_Slime_C')
                assert self.slime_class
                self.slime_half_height = unreal.get_default_object(self.slime_class).get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
                self.report.update(player=self.hero.get_path_name(), profile=profile.get_path_name(),
                                   combat_style=str(profile.combat_style),
                                   player_half_height=hero_capsule.get_scaled_capsule_half_height(),
                                   slime_half_height=self.slime_half_height,
                                   light_montage=profile.light_attacks[0].montage.get_path_name(),
                                   heavy_montage=profile.heavy_attacks[0].montage.get_path_name(),
                                   blade_length=profile.blade_length, hit_half_width=profile.hit_half_width,
                                   blade_base_offset=vector(profile.blade_base_offset),
                                   blade_rotation=profile.blade_rotation.export_text())
                self.begin_case()
            elif self.phase == 'settle':
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.settle_until:
                    return
                if self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                target_movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
                if target_movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                self.widget = self.target.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
                if not isinstance(self.widget, unreal.AscendAbilitySystemWidget):
                    return
                assert self.widget.get_current_health() > 0
                # Correct for different capsule heights. Equal center Z would float
                # Slime up into the sword and hide the reported ground-level miss.
                target_capsule = self.target.get_component_by_class(unreal.CapsuleComponent)
                hero_capsule = self.hero.get_component_by_class(unreal.CapsuleComponent)
                hero_feet = self.hero.get_actor_location().z - hero_capsule.get_scaled_capsule_half_height()
                target_feet = self.target.get_actor_location().z - target_capsule.get_scaled_capsule_half_height()
                assert abs(hero_feet - target_feet) < 5., 'Combatants settled on different floors.'
                assert self.target.get_actor_up_vector().z > .99, 'Slime must be upright for the grounded melee test.'
                # Set the initial facing once, never overwrite authored root
                # rotation during an active montage.
                self.hero.set_actor_rotation(unreal.Rotator(0, 0, 0), True)
                self.pc.set_control_rotation(unreal.Rotator(0, 0, 0))
                self.row.update(health_before=self.widget.get_current_health(),
                                player_start=vector(self.hero.get_actor_location()),
                                player_yaw_before=self.hero.get_actor_rotation().yaw,
                                control_yaw_before=self.pc.get_control_rotation().yaw,
                                target_start=vector(self.target.get_actor_location()),
                                player_feet=hero_feet, target_feet=target_feet,
                                capsule_collision=str(target_capsule.get_collision_enabled()),
                                capsule_object_type=str(target_capsule.get_collision_object_type()))
                self.attack_started = unreal.GameplayStatics.get_time_seconds(self.world)
                self.next_sample = 0.
                self.last_health = self.row['health_before']
                self.last_window = False
                self.row['accepted'] = self.combat.request_attack(self.row['heavy'])
                assert self.row['accepted'], 'The actual player rejected the attack.'
                self.sample()
                if self.row['name'] == 'light_kill':
                    self.row.update(strikes=[], death_seen=False)
                    self.kill_strike_health = self.widget.get_current_health()
                    self.kill_window = False
                    self.transition('kill_swing', 20.)
                elif self.row['name'] == 'light_cancel_windup':
                    # Cancel in the same call before any montage tick can open
                    # the authored damage window; never edit health directly.
                    self.combat.cancel_attack()
                    self.row['cancelled_immediately'] = True
                    self.finish_at = unreal.GameplayStatics.get_time_seconds(self.world) + 1.
                    self.transition('cancel_wait', 8.)
                else:
                    self.transition('swing', 20.)
            elif self.phase == 'swing':
                self.sample()
                if self.combat.is_attacking():
                    return
                assert not self.combat.is_damage_window_open(), 'Damage window survived montage completion.'
                self.finish_at = unreal.GameplayStatics.get_time_seconds(self.world) + .2
                self.transition('finish_case', 5.)
            elif self.phase == 'finish_case':
                self.sample()
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.finish_at:
                    return
                self.row['health_after'] = self.widget.get_current_health()
                self.row['player_yaw_after'] = self.hero.get_actor_rotation().yaw
                self.row['damage'] = self.row['health_before'] - self.row['min_health']
                did_damage = self.row['damage'] > .01
                self.row['passed'] = self.row['damage_window_opened'] and did_damage == self.row['expected_damage']
                if not self.row['passed']:
                    self.row['failure'] = 'No actual notify damage window was sampled.' if not self.row['damage_window_opened'] else ('Expected damage but the actual swing missed.' if self.row['expected_damage'] else 'Out-of-range or behind target took damage.')
                self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
                self.begin_case()
            elif self.phase == 'kill_swing':
                self.sample_kill()
                if self.combat.is_attacking():
                    return
                assert not self.combat.is_damage_window_open(), 'Kill swing left its damage window open.'
                health = self.widget.get_current_health()
                self.row['strikes'].append({'number': len(self.row['strikes']) + 1,
                                            'health_before': self.kill_strike_health,
                                            'health_after': health,
                                            'damage': self.kill_strike_health - health,
                                            'player_yaw_after': self.hero.get_actor_rotation().yaw,
                                            'damage_window_opened': self.kill_window})
                if self.row['death_seen']:
                    # A lethal real hit still deforms the corpse for the authored
                    # settling interval. Collision must already be disabled.
                    self.transition('kill_death_settle', max(10., self.row['death_impact_duration'] + 5.))
                    return
                if len(self.row['strikes']) >= 6:
                    self.finish_kill()
                    return
                self.reset_player()
                target_location = self.target.get_actor_location()
                target_location.x, target_location.y = self.origin.x + 120., self.origin.y
                self.target.set_actor_location(target_location, False, True)
                self.target.set_actor_rotation(unreal.Rotator(pitch=0, yaw=180, roll=0), True)
                self.target.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
                self.settle_until = unreal.GameplayStatics.get_time_seconds(self.world) + .35
                self.transition('kill_ready', 8.)
            elif self.phase == 'kill_ready':
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.settle_until:
                    return
                self.kill_strike_health = self.widget.get_current_health()
                self.kill_window = False
                self.hero.set_actor_rotation(unreal.Rotator(0, 0, 0), True)
                self.pc.set_control_rotation(unreal.Rotator(0, 0, 0))
                assert self.combat.request_attack(False), 'A follow-up real light swing was rejected.'
                self.transition('kill_swing', 20.)
            elif self.phase == 'kill_death_settle':
                assert unreal.SystemLibrary.is_valid(self.target), 'Corpse was removed before its death-impact simulation could be checked.'
                self.sample_kill()
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.kill_stop_check_at:
                    return
                self.row['simulation_stop_checked_at'] = unreal.GameplayStatics.get_time_seconds(self.world)
                self.finish_kill()
            elif self.phase == 'cancel_wait':
                self.sample()
                if unreal.GameplayStatics.get_time_seconds(self.world) < self.finish_at:
                    return
                self.row['health_after'] = self.widget.get_current_health()
                self.row['player_yaw_after'] = self.hero.get_actor_rotation().yaw
                self.row['damage'] = self.row['health_before'] - self.row['min_health']
                self.row['passed'] = (abs(self.row['damage']) < .01
                                      and not self.row['damage_window_opened']
                                      and not self.combat.is_damage_window_open()
                                      and not self.combat.is_attacking())
                if not self.row['passed']:
                    self.row['failure'] = 'A cancelled windup left damage or an active attack window.'
                self.output.write_text(json.dumps(self.report, indent=2), encoding='utf-8')
                self.begin_case()
        except Exception:
            self.close(traceback.format_exc())


previous = getattr(unreal, '_slime_player_combat_check', None)
assert previous is None or previous.closed, 'A Slime player-combat check is already running.'
unreal._slime_player_combat_check = SlimePlayerCombatCheck()

