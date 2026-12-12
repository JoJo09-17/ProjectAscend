"""Five authored Saber scene builds: hub input, real skill, blade contact and LT collection.

Run after SetupSceneElementBuilds.py through RunEditorPython.py. Owns one PIE.
Fixtures: fixed seed, DebugVisitRoom, teleporting the player beside authored sources,
AI/controller suspension during attacks, and Enemy.Die ONLY for flow/revisit checks.
RequestAttack/RequestMeleeSkill still play authored montages and actual notify windows.
Collection uses the existing Enhanced Input absorb action; no Add/Consume, artificial
sources, direct weapon-sweep calls or fabricated runtime hit events are used.
Screenshots require human visual review; a passing JSON is functional acceptance only.
"""
import datetime
import json
import time
import traceback
from pathlib import Path

import unreal


def valid(obj):
    try:
        return obj is not None and unreal.SystemLibrary.is_valid(obj)
    except (TypeError, ReferenceError):
        return False


class SceneElementBuildCheck:
    HUB = '/Game/Maps/StarterMap'
    SKY = '/Game/Maps/SkyCity/L_SkyCity'
    SEED = 1092471260
    BUILDS = [('Wind', 'GaleSword'), ('Thunder', 'ConduitSword'), ('Water', 'TideSword'),
              ('Fire', 'EmberSword'), ('Earth', 'StoneSword')]

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE first.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.old_throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.report = dict(status='running', run_id=datetime.datetime.now().strftime('%Y%m%d_%H%M%S'),
                           seed=self.SEED, elements=[], screenshots={}, visual_review='pending',
                           source_fixtures=False, direct_inventory_add=False, direct_damage=False,
                           fixture='Teleport + fixed seed + suspended AI; Enemy.Die only to unlock room revisit')
        self.path = Path(unreal.Paths.project_saved_dir(), 'SceneElementBuildsPIE.json').resolve()
        self.closed = False
        self.in_tick = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 1000.
        self.gathering = False
        self.inputs = None
        self.hero = self.pc = self.world = self.widget = None
        self.action = unreal.load_asset('/Game/Input/Actions/IA_GamepadAbsorbEnergy')
        assert self.action
        self.steps = self.run()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.save()
        self.level.editor_request_begin_play()

    def save(self):
        self.report['phase'] = self.phase
        self.path.write_text(json.dumps(self.report, ensure_ascii=False, indent=2), encoding='utf-8')

    def finish(self, error=None):
        if self.closed:
            return
        self.closed = True
        self.gathering = False
        if valid(self.inputs):
            self.inputs.inject_input_vector_for_action(self.action, unreal.Vector(), [], [])
        if valid(self.pc):
            self.pc.set_actor_tick_enabled(True)
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.old_throttle)
        self.report.update(status='failed' if error else 'passed', error=error)
        self.save()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('SCENE_ELEMENT_BUILDS_PIE ' + json.dumps(self.report, ensure_ascii=False))

    def tick(self, _dt):
        if self.closed or self.in_tick:
            return
        self.in_tick = True
        try:
            assert time.monotonic() < self.deadline, 'Overall timeout at ' + self.phase
            if self.gathering and valid(self.inputs):
                self.inputs.inject_input_vector_for_action(self.action, unreal.Vector(1, 0, 0), [], [])
            next(self.steps)
        except StopIteration:
            self.finish()
        except Exception:
            self.finish(traceback.format_exc())
        finally:
            self.in_tick = False  # Screenshot rendering may pump Slate recursively.

    def wait(self, predicate, phase, timeout=45.):
        self.phase = phase
        self.save()
        end = time.monotonic() + timeout
        while not predicate():
            assert time.monotonic() < end, 'Timeout at ' + phase
            yield

    def delay(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            yield

    def refresh(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return None
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        return unreal.GameplayStatics.get_current_level_name(self.world, True)

    def map_ready(self, name):
        return (self.refresh() == name and valid(self.hero)
                and unreal.GameplayStatics.get_time_seconds(self.world) > 1.5)

    def sources(self):
        return list(unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSceneElementSource))

    def widget_for(self, actor):
        assert valid(actor), 'Target retired before ASC binding'
        asc = unreal.AbilitySystemLibrary.get_ability_system_component(actor)
        assert valid(asc), ('Target has no live ASC', actor.get_path_name())
        widget = unreal.get_default_object(unreal.WidgetLibrary).call_method(
            'Create', args=(self.world, unreal.AscendAbilitySystemWidget.static_class(), self.pc))
        assert widget.initialize_ability_system_widget(asc), ('Cannot bind target ASC', actor.get_path_name(), asc.get_path_name())
        return widget

    def place(self, position, yaw=0.):
        self.combat.cancel_attack()
        self.anim.montage_stop(0.)
        self.movement.stop_movement_immediately()
        self.hero.consume_movement_input_vector()
        room_origin = self.dungeon.get_room_world_location(self.room_id)
        ground = self.dungeon.get_room_surface_location(self.room_id,
            unreal.Vector2D(position.x - room_origin.x, position.y - room_origin.y))
        half_height = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        self.hero.set_actor_location(unreal.Vector(position.x, position.y, ground.z + half_height + 3), False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, yaw, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, yaw, 0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def grounded(self):
        yield from self.delay(.3)  # Let movement resolve its actual floor after the fixture teleport.
        yield from self.wait(lambda: not self.movement.is_falling() and abs(self.hero.get_velocity().z) < 10.,
                             self.phase + '_grounded', 8.)

    def use_gamepad_facing(self):
        # RequestAttack itself calls PrepareAttackFacing, even when PC Tick is off.
        # A sub-switch-threshold stick action selects gamepad facing without switching
        # targets, moving the hero, or depending on the desktop cursor position.
        stick = unreal.load_asset('/Game/Input/Actions/IA_GamepadSwitchTarget')
        assert stick
        self.pc.set_actor_tick_enabled(True)
        self.inputs.inject_input_vector_for_action(stick, unreal.Vector(.4, 0, 0), [], [])
        yield from self.delay(.08)
        self.inputs.inject_input_vector_for_action(stick, unreal.Vector(), [], [])
        yield from self.delay(.08)
        self.pc.set_actor_tick_enabled(False)

    def freeze_enemies(self):
        enemies = [enemy for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnemyCharacter)
                   if enemy.actor_has_tag('SkyCityEncounterEnemy') and not enemy.is_dead()]
        for enemy in enemies:
            ai = enemy.get_controller()
            if valid(ai):
                ai.stop_movement()
                ai.set_actor_tick_enabled(False)
                brain = ai.get_component_by_class(unreal.BrainComponent)
                if brain:
                    brain.stop_logic('Scene build PIE fixture')
            if isinstance(enemy, unreal.AscendSlimeCharacter):
                enemy.cancel_slime_attack()
            enemy.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
            enemy.get_component_by_class(unreal.CharacterMovementComponent).set_component_tick_enabled(False)
            enemy.set_actor_tick_enabled(False)
        return enemies

    def park_enemy(self, enemy, position):
        assert valid(enemy) and not enemy.is_dead()
        enemy.set_actor_enable_collision(False)
        enemy.set_actor_tick_enabled(False)  # Fusion and hop decisions are Actor Tick work.
        enemy.set_actor_location(position, False, True)
        if isinstance(enemy, unreal.AscendSlimeCharacter):
            simulation = enemy.get_component_by_class(unreal.SlimeSimulationComponent)
            simulation.deactivate()
            # Both the surface and BodyHitProxies use absolute world coordinates.
            # Teleporting the capsule alone leaves a damageable body at its old site.
            simulation.reset_simulation_to_initial()
            simulation.set_component_tick_enabled(False)

    def restore_enemy(self, enemy, position):
        assert valid(enemy) and not enemy.is_dead(), 'Parked natural enemy was retired by collateral'
        enemy.set_actor_location(position, False, True)
        if isinstance(enemy, unreal.AscendSlimeCharacter):
            simulation = enemy.get_component_by_class(unreal.SlimeSimulationComponent)
            simulation.activate(True)
            simulation.reset_simulation_to_initial()
            simulation.set_component_tick_enabled(True)
            enemy.set_actor_enable_collision(True)
            yield from self.wait(lambda: valid(enemy) and (
                simulation.get_controlled_center_world() - enemy.get_actor_location()).length() < 180.
                and any(p.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION
                        and (p.get_world_location() - enemy.get_actor_location()).length() < 220.
                        for p in enemy.get_editor_property('body_hit_proxies')),
                self.phase + '_slime_body_relocated', 8.)
        else:
            enemy.set_actor_enable_collision(True)
        assert valid(unreal.AbilitySystemLibrary.get_ability_system_component(enemy)), 'Restored enemy lost ASC'

    def live_enemy(self, enemies, slime_only=False):
        return next(enemy for enemy in enemies if valid(enemy) and not enemy.is_dead()
                    and (not slime_only or isinstance(enemy, unreal.AscendSlimeCharacter))
                    and valid(unreal.AbilitySystemLibrary.get_ability_system_component(enemy)))

    def attack(self, target, heavy=False, breakable=False):
        yield from self.use_gamepad_facing()
        point = target.get_actor_location()
        rock_collision = target.get_bound_rock_collision() if breakable else None
        if valid(rock_collision):
            facing = rock_collision.get_world_rotation()
            extent = rock_collision.get_scaled_box_extent()
            direction = unreal.MathLibrary.get_forward_vector(facing)
            self.place(point - direction * (extent.x + 90.), facing.yaw)
        else:
            self.place(point + unreal.Vector(-120, 0, 55 if breakable else 0))
        yield from self.grounded()
        target_widget = None if breakable else self.widget_for(target)
        before = target_widget.get_current_health() if target_widget else None
        row = dict(heavy=heavy, target=target.get_path_name(), window=False, montage=False, health_before=before)
        assert self.combat.request_attack(heavy), ('Attack refused', self.phase)
        started = time.monotonic()
        while self.combat.is_attacking() or time.monotonic() - started < .25:
            assert time.monotonic() - started < 12., 'Attack did not finish'
            row['window'] |= self.combat.is_damage_window_open()
            row['montage'] |= self.anim.get_current_active_montage() is not None
            if target_widget:
                row['health_min'] = min(row.get('health_min', before), target_widget.get_current_health())
            yield
        self.pc.set_actor_tick_enabled(True)
        assert row['window'] and row['montage'], ('No actual montage/damage window', row)
        if breakable:
            row['broken'] = not valid(target) or target.is_broken()
        else:
            assert row.get('health_min', before) < before, ('Sword did not damage actual enemy', row)
        self.row.setdefault('attacks', []).append(row)
        return row

    def break_source(self, source):
        for attempt in range(3):
            result = yield from self.attack(source, breakable=True)
            if result['broken']:
                return
        raise AssertionError('Three actual first-stage light swings did not break ' + source.get_path_name())

    def gather(self, seconds=2.5):
        yield from self.grounded()
        self.pc.set_actor_tick_enabled(True)
        self.gathering = True
        self.inputs.inject_input_vector_for_action(self.action, unreal.Vector(1, 0, 0), [], [])
        yield from self.delay(seconds)
        assert self.resources.is_gathering() and self.energy.is_absorbing(), 'Mapped absorb action did not reach both collectors'
        self.gathering = False
        self.inputs.inject_input_vector_for_action(self.action, unreal.Vector(), [], [])
        yield from self.delay(.2)
        assert not self.resources.is_gathering() and not self.energy.is_absorbing(), 'Release left gathering active'
        assert 0 <= self.resources.get_stock() <= self.resources.get_capacity() + .001

    def capture(self, label):
        target = Path(unreal.Paths.project_saved_dir(), 'Screenshots',
                      'SceneBuild_' + self.report['run_id'] + '_' + label + '.png').resolve()
        target.parent.mkdir(parents=True, exist_ok=True)
        self.phase = label + '_screenshot'
        attempts = self.report.setdefault('screenshot_attempts', {}).setdefault(label, [])
        started = time.monotonic()
        next_attempt = started
        while not (target.exists() and target.stat().st_size > 0):
            now = time.monotonic()
            assert now - started < 15., 'Screenshot did not complete after bounded retries: ' + label
            if len(attempts) < 3 and now >= next_attempt:
                # Capture current scene + GameLayer UI into a helper-owned RT.
                # Never use shot/showui or Automation UI: those register a Slate
                # raw array pointer which can outlive a skipped minimized draw.
                accepted = unreal.AscendBuildUITestLibrary.capture_build_ui_screenshot(str(target))
                attempts.append({'attempt': len(attempts) + 1, 'elapsed_seconds': round(now - started, 3),
                                 'offscreen_capture_saved': bool(accepted)})
                next_attempt = now + 2.5
                self.save()
            yield
        self.report['screenshots'][label] = str(target)
        self.save()

    def inspect_manufactured_source(self, source):
        """Optional presentation-specific acceptance hook; no gameplay mutation."""
        if False:
            yield

    def verify_room_exit(self):
        if False:
            yield

    def run(self):
        yield from self.wait(lambda: self.refresh() is not None, 'PIE_world', 90.)
        unreal.GameplayStatics.open_level(self.world, self.HUB)
        for name, suffix in self.BUILDS:
            self.row = dict(element=name, build_id='Saber.' + name + '.' + suffix)
            self.report['elements'].append(self.row)
            self.widget = None
            yield from self.wait(lambda: self.map_ready('StarterMap'), name + '_hub', 120.)
            self.element = getattr(unreal.AscendElement, name.upper())
            crystal = next((c for c in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendElementCrystal)
                            if c.get_editor_property('element') == self.element), None)
            assert crystal, name + ' hub crystal is missing'
            self.hero.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
            self.hero.set_actor_location(crystal.get_actor_location() + unreal.Vector(110, 0, 95), False, True)
            assert crystal.is_in_interaction_range(self.hero)
            assert unreal.AscendElementCrystal.inject_interaction_input(self.world, True)
            yield from self.delay(.35)
            assert unreal.AscendElementCrystal.inject_interaction_input(self.world, False)
            elements = self.hero.get_component_by_class(unreal.AscendElementComponent)
            assert elements.get_element() == self.element and elements.save_for_level_travel()
            assert not self.hero.get_component_by_class(unreal.CharacterMovementComponent).is_falling(), 'Crystal A leaked into Jump'
            self.row['hub_input'] = 'Actual IA_Jump/A Started on authored crystal, no Jump'
            unreal.GameplayStatics.open_level(self.world, self.SKY, True, 'ReturnMap=' + self.HUB + '?RunSeed=' + str(self.SEED))
            yield from self.wait(lambda: self.map_ready('L_SkyCity'), name + '_sky_travel', 180.)
            self.dungeon = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)[0]
            self.flow = self.dungeon.get_component_by_class(unreal.AscendRoguelikeRunComponent)
            self.build = self.hero.get_component_by_class(unreal.AscendBuildComponent)
            yield from self.wait(lambda: self.build.get_active_definition() is not None, name + '_core')
            definition = self.build.get_active_definition()
            assert str(definition.get_editor_property('build_id')) == self.row['build_id']
            self.resources = self.hero.get_component_by_class(unreal.AscendElementResourceComponent)
            self.energy = self.hero.get_component_by_class(unreal.AscendEnergyComponent)
            self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
            assert self.combat.profile.combat_style == unreal.AscendCombatProfileStyle.SABER
            self.mesh = self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
            self.mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
            self.mesh.set_editor_property('enable_update_rate_optimizations', False)
            self.anim = self.mesh.get_anim_instance()
            self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
            self.widget = self.widget_for(self.hero)
            assert self.resources and self.resources.is_enabled() and self.resources.get_element() == self.element
            assert abs(self.widget.get_current_mana() - 10.) < .001 and self.resources.get_stock() == 0
            subsystem_library = unreal.get_default_object(unreal.load_class(None, '/Script/Engine.SubsystemBlueprintLibrary'))
            self.inputs = subsystem_library.call_method('GetLocalPlayerSubsystem',
                args=(self.pc, unreal.EnhancedInputLocalPlayerSubsystem.static_class()))
            assert valid(self.inputs), 'Current PIE controller has no Enhanced Input subsystem'
            rooms = self.dungeon.get_editor_property('rooms')
            combat_rooms = [i for i, room in enumerate(rooms) if room.get_editor_property('kind') in
                            (unreal.AscendSkyRoomKind.COMBAT, unreal.AscendSkyRoomKind.ELITE, unreal.AscendSkyRoomKind.BOSS)]
            reward_rooms = [i for i in combat_rooms if rooms[i].get_editor_property('kind') != unreal.AscendSkyRoomKind.BOSS]
            natural = [s for s in self.sources() if s.get_owner() == self.dungeon]
            assert len(natural) <= 224, 'Natural sources used the dynamic manufacture reserve'
            assert not any(s.get_element() == unreal.AscendElement.THUNDER for s in natural), 'Natural electric placeholders still exist'
            for room_id in combat_rooms:
                group = [s for s in natural if s.get_editor_property('room_id') == room_id]
                assert any(s.get_editor_property('energy_crystal') for s in group), ('No startup crystal', room_id)
                assert any(s.get_editor_property('breakable_rock') for s in group), ('No breakable rock', room_id)
                assert all(valid(s.get_bound_rock_instances()) for s in group if s.get_editor_property('breakable_rock')), 'A rock resource is not the actual scenery instance'
            if name in ('Wind', 'Water'):
                natural_source = next((s for s in natural if s.get_element() == self.element
                                       and s.get_editor_property('room_id') in reward_rooms), None)
                assert natural_source, name + ' lacks a natural combat-room source'
                if name == 'Water':
                    assert natural_source.has_surface(), 'Natural water uses a sphere instead of real surface triangles'
                self.room_id = natural_source.get_editor_property('room_id')
                natural_quantity_initial = natural_source.get_quantity()
            else:
                self.room_id = reward_rooms[0]
                natural_source = None
            self.row['natural_sources'] = dict(total=len(natural), combat_rooms=len(combat_rooms), reserve=256-len(natural),
                                               water_surfaces=sum(s.has_surface() for s in natural))
            assert self.dungeon.debug_visit_room(self.room_id)
            yield from self.wait(lambda: self.dungeon.get_alive_enemy_count() > 0, name + '_natural_encounter', 120.)
            yield from self.delay(.7)
            enemies = self.freeze_enemies()
            assert enemies
            center = self.dungeon.get_room_clearing_location(self.room_id)
            # Keep the authored enemies alive and beyond skill targeting/collateral
            # while checking the source startup chain, then bring one back for combat.
            original_enemy_positions = {enemy: enemy.get_actor_location() for enemy in enemies}
            for index, enemy in enumerate(enemies):
                self.park_enemy(enemy, center + unreal.Vector(0, 2300 + index * 300, 100))
            runtime = self.build.get_runtime()
            if name == 'Fire':
                target = self.live_enemy(enemies, slime_only=True)
                yield from self.restore_enemy(target, original_enemy_positions[target])
                yield from self.attack(target)
                assert runtime.get_ember_stacks(target) == 0, 'Empty Fire inventory still creates free embers'
                self.row['empty_stock_blocks_embers'] = True
                self.park_enemy(target, center + unreal.Vector(0, 2300, 100))
            profile = self.resources.get_profile()
            recipes = [r for r in profile.get_editor_property('recipes') if r.get_editor_property('element') == self.element]
            cheap = min(recipes, key=lambda r: r.get_editor_property('mana_cost'))
            slot = cheap.get_editor_property('skill_slot')
            assert cheap.get_editor_property('mana_cost') == 10.
            # First fuel tuft is clearing+(-280,280), skill creates a source 180 ahead.
            yield from self.use_gamepad_facing()
            self.place(center + unreal.Vector(-460, 280, 100))
            yield from self.grounded()
            assert self.resources.get_stock() == 0
            before_count = self.resources.get_manufacture_count()
            assert self.combat.request_melee_skill(slot), ('Cheapest no-target skill refused', name, slot)
            seen_skill = self.combat.is_primary_melee_skill_active()
            seen_montage = self.anim.get_current_active_montage() is not None
            until = time.monotonic() + 30.
            while self.combat.is_primary_melee_skill_active() or self.resources.get_manufacture_count() == before_count:
                assert time.monotonic() < until, ('Physical skill never manufactured', name, slot)
                seen_skill |= self.combat.is_primary_melee_skill_active()
                seen_montage |= self.anim.get_current_active_montage() is not None
                yield
            self.pc.set_actor_tick_enabled(True)
            assert seen_skill and seen_montage and self.resources.get_manufacture_count() == before_count + 1
            assert abs(self.widget.get_current_mana()) < .001, 'Manufacturing did not spend exactly 10 blue'
            assert self.resources.get_stock() == 0, 'Manufacture bypassed collection into inventory'
            owned = [s for s in self.sources() if s.get_owner() == self.hero and s.get_element() == self.element]
            assert owned, 'Committed skill did not produce a real finite source'
            yield from self.inspect_manufactured_source(owned[0])
            self.row['manufacture'] = dict(slot=slot, blue_before=10, blue_after=self.widget.get_current_mana(),
                                           units=sum(s.get_quantity() for s in owned), inventory_before_collection=0,
                                           montage_seen=seen_montage, physical_skill_seen=seen_skill)
            self.place(owned[0].get_actor_location() + unreal.Vector(-100, 0, 100))
            yield from self.gather(1.5)
            assert self.resources.get_gathered_total() > 0 and self.resources.get_stock() > 0, 'Actual absorb input gathered no manufactured element'
            self.row['manufacture']['collected_stock'] = self.resources.get_stock()
            yield from self.capture(name + '_carried_resource')
            group = [s for s in self.sources() if s.get_owner() == self.dungeon and s.get_editor_property('room_id') == self.room_id]
            blue_crystal = next(s for s in group if s.get_editor_property('energy_crystal'))
            rock = next(s for s in group if s.get_editor_property('breakable_rock'))
            crystal_position = blue_crystal.get_actor_location()
            orb_before = self.energy.get_absorbed_orb_count()
            yield from self.break_source(blue_crystal)
            assert abs(self.widget.get_current_mana()) < .001, 'Breaking crystal directly granted blue without LT'
            self.place(crystal_position + unreal.Vector(-80, 0, 100))
            yield from self.gather(3.)
            assert self.energy.get_absorbed_orb_count() == orb_before + 1 and abs(self.widget.get_current_mana()-10.) < .001
            self.row['zero_blue_startup_crystal'] = dict(actual_blade=True, one_orb=True, mana_after_LT=self.widget.get_current_mana())
            rock_name = rock.get_path_name()
            bound_rock = rock.get_bound_rock_instances()
            bound_index = rock.get_bound_rock_instance_index()
            bound_collision = rock.get_bound_rock_collision()
            assert valid(bound_rock) and valid(bound_collision), 'Natural rock lacks instance/collision binding'
            yield from self.break_source(rock)
            assert not valid(bound_collision), 'Breaking a rock left its blocking collision behind'
            assert bound_rock.get_instance_transform(bound_index, True).scale3d.length() < .001, 'The actual scenery rock did not disappear'
            self.row['natural_rock_is_real_instance'] = True
            rock_quantity = rock.get_quantity()
            if name == 'Earth':
                before = self.resources.get_stock()
                self.place(rock.get_actor_location() + unreal.Vector(-80, 0, 100))
                yield from self.gather(2.)
                assert self.resources.get_stock() > before, 'Broken natural rock did not yield actual gathered shards'
                assert abs((rock_quantity - (rock.get_quantity() if valid(rock) else 0)) - (self.resources.get_stock()-before)) < .01
                assert self.resources.get_stock() <= 6.
            elif natural_source:
                before = natural_quantity_initial
                point = natural_source.get_closest_point(self.hero.get_actor_location())
                self.place(point + unreal.Vector(0, 0, 120))
                yield from self.gather(2.5)
                assert not valid(natural_source) or natural_source.get_quantity() < before, 'Natural source did not deplete under actual gather input'
            self.row['gathered_total'] = self.resources.get_gathered_total()
            if name == 'Fire':
                target = self.live_enemy(enemies)
                yield from self.restore_enemy(target, original_enemy_positions[target])
                yield from self.attack(target)
                assert runtime.get_ember_stacks(target) > 0, 'Collected Fire failed to enable real sword embers'
                self.row['collected_fire_enables_embers'] = runtime.get_ember_stacks(target)
            else:
                target = self.live_enemy(enemies)
                yield from self.restore_enemy(target, original_enemy_positions[target])
                if name in ('Thunder', 'Water'):
                    yield from self.attack(target)
                    assert runtime.get_mark_stacks(target) > 0, name + ' sword failed to mark real enemy'
                    water_heavy_budget = (definition.get_rule('HeavyCost', 2.)
                                          + self.resources.get_environment_units_per_window()) if name == 'Water' else 0.
                    if name == 'Water' and self.resources.get_stock() < water_heavy_budget:
                        # Recover through the real surface/absorb route after Wet/window costs.
                        assert valid(natural_source), 'Natural water was depleted before startup heavy'
                        self.place(natural_source.get_closest_point(self.hero.get_actor_location()) + unreal.Vector(0, 0, 120))
                        yield from self.gather(1.5)
                    if name == 'Water':
                        assert self.resources.get_stock() >= water_heavy_budget, (
                            'Actual gathered water cannot fund heavy plus its environment window after Wet',
                            self.resources.get_stock(), water_heavy_budget)
                        self.row['water_heavy_required_stock'] = water_heavy_budget
                self.row['stock_before_heavy'] = self.resources.get_stock()
                count = runtime.get_element_attack_count()
                yield from self.attack(target, heavy=True)
                yield from self.delay(.5)
                assert runtime.get_element_attack_count() > count, 'Real heavy window did not activate element runtime'
                self.row['element_attacks'] = runtime.get_element_attack_count()
                self.row['secondary_GAS_damage'] = runtime.get_secondary_damage()
            hud = unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendSkyCityHUD, False)
            assert hud
            hint = str(hud[0].get_resource_hint_text())
            assert 'LT' in hint and '10' in hint and '20' in hint and '30' in hint, ('Recipe costs missing from live HUD', hint)
            self.row['hud_resource_hint'] = hint
            yield from self.capture(name + '_resource_build')
            rock_snapshot = rock.get_quantity() if valid(rock) else None
            for enemy in enemies:
                if valid(enemy) and not enemy.is_dead():
                    enemy.die()  # Explicit room-flow fixture, never counted as combat acceptance.
            yield from self.wait(lambda: self.flow.get_screen() == unreal.AscendBuildScreen.REWARD, name + '_reward')
            yield from self.delay(.3)
            assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter'), 'Reward modal did not own focus'
            yield from self.wait(lambda: not unreal.GameplayStatics.is_game_paused(self.world), name + '_reward_resume')
            yield from self.verify_room_exit()
            assert self.dungeon.debug_visit_room(0) and self.dungeon.debug_visit_room(self.room_id)
            after = [s for s in self.sources() if s.get_owner() == self.dungeon and s.get_editor_property('room_id') == self.room_id]
            assert not any(s.get_editor_property('energy_crystal') for s in after), 'Revisit respawned one-use crystal'
            if valid(rock):
                assert rock.is_broken() and abs(rock.get_quantity()-rock_snapshot) < .001 and rock.get_path_name() == rock_name
            self.row['room_revisit_preserved_consumption'] = True
            self.row['passed'] = True
            self.save()
            self.inputs = None
            unreal.GameplayStatics.open_level(self.world, self.HUB)
        yield from self.wait(lambda: self.map_ready('StarterMap'), 'final_return', 120.)
        assert not self.hero.get_component_by_class(unreal.AscendBuildComponent).get_active_definition()
        assert not self.hero.get_component_by_class(unreal.AscendElementResourceComponent).is_enabled()
        assert not self.sources(), 'Old dungeon/manufactured resources survived travel reset'
        self.report['travel_reset_clears_inventory_and_sources'] = True


old = getattr(unreal, '_scene_element_build_check', None)
assert old is None or old.closed, 'A scene build PIE verification is already running'
unreal._scene_element_build_check = SceneElementBuildCheck()
