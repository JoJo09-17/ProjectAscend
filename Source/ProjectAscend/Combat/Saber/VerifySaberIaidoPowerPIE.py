"""Exercise real Saber montages in a temporary PIE world, then stop PIE.

Run in the editor after the asset setup. To cancel while running:
    unreal._saber_iaido_power_check.cancel()
The check does not save assets or alter the editor world. It requires a Saber
player, uses real energy orbs, and records results in Saved/SaberIaidoPowerPIE.json.
"""
import json
import math
import time
import traceback
from pathlib import Path
import unreal


def vector(value):
    return [round(value.x, 4), round(value.y, 4), round(value.z, 4)]


def planar(value):
    return math.hypot(value.x, value.y)


class SaberIaidoPowerCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.closed = False
        self.phase = 'initialize'
        self.deadline = time.monotonic() + 90.
        self.phase_deadline = time.monotonic() + 25.
        self.target = None
        self.target_widget = None
        self.energy = None
        self.next_sample = 0.
        self.report = {'status': 'running', 'events': [], 'samples': [], 'iaido': {}, 'power': {}, 'spin': {}}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def transition(self, phase, timeout=12.):
        self.phase = phase
        self.phase_deadline = time.monotonic() + timeout

    def cancel(self):
        if not self.closed:
            self.report['status'] = 'cancelled'
            self.close()

    def close(self):
        if self.closed:
            return
        self.closed = True
        # Ending PIE by hand can invalidate actor wrappers before the next callback.
        # Always remove our callback, restore throttling and persist the result.
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.throttle)
        if self.level.is_in_play_in_editor():
            try:
                if self.energy and self.editor.get_game_world():
                    self.energy.set_absorbing(False)
            except Exception:
                self.report['cleanup_note'] = traceback.format_exc()
            self.level.editor_request_end_play()
        self.report['last_phase'] = self.phase
        Path(unreal.Paths.project_saved_dir(), 'SaberIaidoPowerPIE.json').write_text(
            json.dumps(self.report, indent=2), encoding='utf-8')
        print('SABER_IAIDO_POWER_PIE', self.report['status'], self.report.get('error', ''))

    def health(self):
        return self.target_widget.get_current_health() if self.target_widget else None

    def snapshot(self, event=None):
        now = unreal.GameplayStatics.get_time_seconds(self.world)
        if event is None and now < self.next_sample:
            return
        self.next_sample = now + .05
        row = {'time': now, 'phase': self.phase, 'active_slot': self.combat.get_active_melee_skill_slot(),
               'stage': self.combat.get_primary_melee_skill_stage(), 'energy': self.hud.get_current_mana(),
               'cooldowns': [self.combat.get_melee_skill_cooldown_remaining(i) for i in (1, 2, 3)],
               'position': vector(self.hero.get_actor_location()), 'velocity': vector(self.hero.get_velocity()),
               'root': vector(self.mesh.get_socket_location('root')), 'pelvis': vector(self.mesh.get_socket_location('pelvis')),
               'movement_mode': str(self.movement.movement_mode), 'damage_window': self.combat.is_damage_window_open(),
               'target_health': self.health(),
               'target_position': vector(self.target.get_actor_location()) if self.target else None}
        if event:
            row['event'] = event
            self.report['events'].append(row)
        else:
            self.report['samples'].append(row)

    def begin_refill(self, next_phase):
        self.refill_next = next_phase
        self.orbs_before = {orb.get_path_name() for orb in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnergyOrb)}
        unreal.SystemLibrary.execute_console_command(self.world, 'ascend.Energy.SpawnOrb 1 0', self.pc)
        self.transition('place_orb', 8.)

    def initialize(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        if not self.hero:
            return
        hud = [w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendAbilitySystemWidget, False)
               if w.get_class().get_name() == 'WBP_MainHUD_C']
        if not hud:
            return
        self.hud = hud[0]
        self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
        assert self.combat and self.combat.get_primary_melee_skill_profile(), 'PIE player has no Saber skills'
        assert self.combat.get_primary_melee_skill_profile().get_name() == 'DA_Saber_Spin', 'PIE must use the Saber character profile'
        assert self.combat.get_melee_skill_profile(2).get_name() == 'DA_Saber_Iaido'
        assert self.combat.get_melee_skill_profile(3).get_name() == 'DA_Saber_Power'
        self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        self.mesh = self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        if self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
            return
        assert abs(self.hud.get_max_mana() - 100.) < .01, 'This check expects the default 100-point energy pool'
        self.energy = self.hero.get_component_by_class(unreal.AscendElementComponent)
        self.origin = self.hero.get_actor_location()
        self.rotation = self.hero.get_actor_rotation()
        self.forward = self.hero.get_actor_forward_vector()
        self.pc.set_control_rotation(self.rotation)
        enemies = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnemyCharacter)
        for enemy in enemies:
            ai = enemy.get_controller()
            if ai:
                brain = ai.get_component_by_class(unreal.BrainComponent)
                if brain:
                    brain.stop_logic('Saber single skill PIE check')
            enemy.set_actor_tick_enabled(False)
            enemy.set_actor_enable_collision(False)
            movement = enemy.get_component_by_class(unreal.CharacterMovementComponent)
            if movement:
                movement.disable_movement()
            # Disabled enemies still satisfy the hostility query. Move only the PIE
            # copies out of targeting range so this checks the new training target.
            enemy.set_actor_location(enemy.get_actor_location() + unreal.Vector(100000, 100000, 0), False, True)
        self.report['disabled_original_enemies'] = len(enemies)
        self.dummies_before = {d.get_path_name() for d in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendDummyEnemy)}
        unreal.SystemLibrary.execute_console_command(self.world, 'summon /Game/Blueprints/AI/BP_Dummy.BP_Dummy_C', self.pc)
        self.transition('place_dummy', 8.)

    def tick(self, delta_time):
        if self.closed:
            return
        try:
            assert time.monotonic() < self.deadline, 'PIE overall timeout'
            assert time.monotonic() < self.phase_deadline, 'PIE phase timeout: ' + self.phase
            if self.phase == 'initialize':
                self.initialize()
                return
            if not self.editor.get_game_world():
                self.cancel()
                return
            self.snapshot()
            if self.phase == 'place_dummy':
                found = [d for d in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendDummyEnemy)
                         if d.get_path_name() not in self.dummies_before]
                if not found:
                    return
                assert len(found) == 1
                self.target = found[0]
                self.target.set_actor_location(self.origin + self.forward * 300., False, True)
                self.target.set_actor_rotation(unreal.Rotator(yaw=self.rotation.yaw + 180.), True)
                self.target.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
                self.transition('settle_dummy', 6.)
            elif self.phase == 'settle_dummy':
                target_movement = self.target.get_component_by_class(unreal.CharacterMovementComponent)
                widget_component = self.target.get_component_by_class(unreal.WidgetComponent)
                self.target_widget = widget_component.get_user_widget_object() if widget_component else None
                if target_movement.movement_mode != unreal.MovementMode.MOVE_WALKING or not isinstance(self.target_widget, unreal.AscendAbilitySystemWidget):
                    return
                assert self.health() > 0
                self.target_start = self.target.get_actor_location()
                self.target_forward = self.target.get_actor_forward_vector()
                assert abs(self.target_start.z - self.origin.z) < 160., 'Training target settled on a different floor'
                self.begin_refill('start_iaido')
            elif self.phase == 'place_orb':
                found = [orb for orb in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnergyOrb)
                         if orb.get_path_name() not in self.orbs_before]
                if not found:
                    return
                found[-1].set_editor_property('energy', 100.)
                found[-1].set_actor_location(self.energy.get_absorb_anchor(), False, True)
                self.energy.set_absorbing(True)
                self.transition('absorb_orb', 6.)
            elif self.phase == 'absorb_orb':
                if self.hud.get_current_mana() < 99.99:
                    return
                self.energy.set_absorbing(False)
                self.transition(self.refill_next)
            elif self.phase == 'start_iaido':
                self.iaido_health = self.health()
                self.iaido_start = unreal.GameplayStatics.get_time_seconds(self.world)
                assert self.combat.request_melee_skill(2), 'Iaido rejected a grounded, visible target 300 cm ahead'
                assert self.combat.get_active_melee_skill_slot() == 2
                assert abs(self.hud.get_current_mana() - 80.) < .01
                assert 4.99 <= self.combat.get_melee_skill_cooldown_remaining(2) <= 5.001
                assert not self.combat.request_melee_skill(2), 'Repeated LB restarted an active skill'
                self.report['iaido']['initial_health'] = self.iaido_health
                self.report['iaido']['activation_energy'] = self.hud.get_current_mana()
                self.snapshot('iaido_started')
                self.transition('watch_iaido', 10.)
            elif self.phase == 'watch_iaido':
                assert abs(self.hud.get_current_mana() - 80.) < .01, 'Iaido charged more than 20 points'
                elapsed = unreal.GameplayStatics.get_time_seconds(self.world) - self.iaido_start
                assert abs(self.combat.get_melee_skill_cooldown_remaining(2) - max(0., 5. - elapsed)) < .02, 'Iaido cooldown did not count five world seconds'
                position = self.hero.get_actor_location()
                if 'rear_dot' not in self.report['iaido'] and planar(position - self.origin) > 200.:
                    offset = position - self.target_start
                    distance = planar(offset)
                    rear_dot = (offset.x * self.target_forward.x + offset.y * self.target_forward.y) / max(1., distance)
                    hero_forward = self.hero.get_actor_forward_vector()
                    facing_dot = -(offset.x * hero_forward.x + offset.y * hero_forward.y) / max(1., distance)
                    assert rear_dot < -.9 and facing_dot > .9, 'Iaido did not end behind and facing its target'
                    self.report['iaido'].update(rear_dot=rear_dot, facing_dot=facing_dot, rear_distance_cm=distance,
                                                 blink_position=vector(position))
                    self.snapshot('iaido_blinked')
                if self.health() < self.iaido_health and 'hit_health' not in self.report['iaido']:
                    self.report['iaido']['hit_health'] = self.health()
                    self.snapshot('iaido_hit')
                if self.combat.get_active_melee_skill_slot() == 0:
                    assert 'rear_dot' in self.report['iaido'], 'Iaido never teleported'
                    assert 'hit_health' in self.report['iaido'], 'Iaido never damaged the target'
                    assert abs(self.health() - self.report['iaido']['hit_health']) < .01, 'Iaido damaged again after its first observed hit'
                    assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
                    assert self.combat.get_melee_skill_cooldown_remaining(2) > 0
                    assert not self.combat.request_melee_skill(2), 'Iaido restarted before its cooldown expired'
                    self.report['iaido']['damage'] = self.iaido_health - self.health()
                    self.report['iaido']['end_cooldown'] = self.combat.get_melee_skill_cooldown_remaining(2)
                    self.snapshot('iaido_completed')
                    self.hero.set_actor_location(self.origin, False, True)
                    self.hero.set_actor_rotation(self.rotation, True)
                    self.movement.stop_movement_immediately()
                    self.pc.set_control_rotation(self.rotation)
                    self.begin_refill('start_power')
            elif self.phase == 'start_power':
                if self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                self.power_start = self.hero.get_actor_location()
                self.power_health = self.health()
                self.power_time = unreal.GameplayStatics.get_time_seconds(self.world)
                assert self.combat.request_melee_skill(3), 'Power rejected a full energy pool'
                assert self.combat.get_active_melee_skill_slot() == 3
                assert abs(self.hud.get_current_mana()) < .01
                assert 9.99 <= self.combat.get_melee_skill_cooldown_remaining(3) <= 10.001
                assert not self.combat.request_melee_skill(3)
                self.report['power'].update(initial_health=self.power_health, max_planar_cm=0., max_height_cm=0.,
                                             activation_energy=self.hud.get_current_mana())
                self.snapshot('power_started')
                self.transition('watch_power', 15.)
            elif self.phase == 'watch_power':
                assert abs(self.hud.get_current_mana()) < .01, 'Power energy changed during the cast'
                elapsed = unreal.GameplayStatics.get_time_seconds(self.world) - self.power_time
                assert abs(self.combat.get_melee_skill_cooldown_remaining(3) - max(0., 10. - elapsed)) < .02, 'Power cooldown did not count ten world seconds'
                if self.combat.get_active_melee_skill_slot() == 3:
                    assert self.movement.movement_mode == unreal.MovementMode.MOVE_FLYING, 'Power lost vertical root-motion movement before completion'
                offset = self.hero.get_actor_location() - self.power_start
                self.report['power']['max_planar_cm'] = max(self.report['power']['max_planar_cm'], planar(offset))
                self.report['power']['max_height_cm'] = max(self.report['power']['max_height_cm'], offset.z)
                if self.combat.get_active_melee_skill_slot() == 0:
                    assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
                    assert self.movement.movement_mode != unreal.MovementMode.MOVE_FLYING, 'Power left its flight state active'
                    assert self.combat.get_melee_skill_cooldown_remaining(3) > 0
                    assert self.health() < self.power_health, 'Power never damaged the training target'
                    self.report['power'].update(damage=self.power_health - self.health(),
                        final_health=self.health(), end_cooldown=self.combat.get_melee_skill_cooldown_remaining(3),
                        natural_duration=unreal.GameplayStatics.get_time_seconds(self.world) - self.power_time)
                    self.snapshot('power_completed')
                    self.transition('land_power', 8.)
            elif self.phase == 'land_power':
                if self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                assert self.movement.gravity_scale > 0., 'Power left gravity disabled'
                self.report['power']['landed_position'] = vector(self.hero.get_actor_location())
                self.report['power']['gravity_restored'] = True
                assert self.combat.get_melee_skill_cooldown_remaining(2) == 0., 'Iaido did not recover after five seconds'
                self.begin_refill('check_cooldowns')
            elif self.phase == 'check_cooldowns':
                assert self.combat.get_melee_skill_cooldown_remaining(3) > 0., 'Power cooldown ended before the rejection check'
                assert not self.combat.request_melee_skill(3), 'Power restarted while cooling despite full energy'
                assert abs(self.hud.get_current_mana() - 100.) < .01, 'Rejected Power spent energy'
                assert self.combat.get_melee_skill_cooldown_remaining(1) == 0.
                assert self.combat.request_melee_skill(1), 'The independent primary skill was unavailable'
                assert 4.99 <= self.combat.get_melee_skill_cooldown_remaining(1) <= 5.001
                self.report['spin']['activation_cooldown'] = self.combat.get_melee_skill_cooldown_remaining(1)
                self.snapshot('spin_cooldown_started')
                self.combat.cancel_attack()
                assert not self.combat.is_damage_window_open()
                assert self.combat.get_melee_skill_cooldown_remaining(1) > 0.
                assert not self.combat.request_melee_skill(1), 'Primary cancellation erased its five-second cooldown'
                self.report['spin']['cancel_preserved_cooldown'] = True
                self.transition('final_land', 8.)
            elif self.phase == 'final_land':
                if self.movement.movement_mode != unreal.MovementMode.MOVE_WALKING:
                    return
                assert self.combat.get_active_melee_skill_slot() == 0 and not self.combat.is_attacking()
                assert not self.combat.is_damage_window_open()
                self.snapshot('all_checks_completed')
                self.report['status'] = 'passed'
                self.close()
        except Exception:
            self.report['status'] = 'failed'
            self.report['error'] = traceback.format_exc()
            self.close()


previous = getattr(unreal, '_saber_iaido_power_check', None)
assert previous is None or previous.closed, 'A Saber skill PIE check is already running; cancel it first'
unreal._saber_iaido_power_check = SaberIaidoPowerCheck()
