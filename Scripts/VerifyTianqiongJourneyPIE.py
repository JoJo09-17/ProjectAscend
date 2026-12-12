"""Chapter acceptance with real Enhanced Input / Slate routes and an isolated save.

Repositioning the player and Enemy.Die are explicit flow fixtures, not combat claims.
No CompleteRepair/RecordDungeonVictory/BeginDungeon calls fabricate chapter progress.
Actual movement walks all three bridges. A fresh PIE session verifies disk continuation.
"""
import datetime
import json
import time
import traceback
from pathlib import Path
import unreal


def valid(value):
    try:
        return value is not None and unreal.SystemLibrary.is_valid(value)
    except (TypeError, ReferenceError):
        return False


class TianqiongCheck:
    MAP = '/Game/Maps/Journey/L_Tianqiong'
    def __init__(self, report_name='TianqiongJourneyPIE.json'):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.old_throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.cdo = unreal.get_default_object(unreal.AscendJourneySubsystem)
        self.old_slot = self.cdo.get_editor_property('save_slot_name')
        self.run_id = datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
        self.slot = 'JourneyPIE_' + self.run_id
        self.cdo.set_editor_property('save_slot_name', self.slot)
        self.path = Path(unreal.Paths.project_saved_dir(), report_name)
        self.report = dict(status='running', run_id=self.run_id, save_slot=self.slot, user_save_modified=False,
                           cases=[], screenshots={}, fixture='Player reposition / natural Enemy.Die for flow; actual Slate E/A and Enhanced Input bridge movement',
                           physical_gamepad_claimed=False, actual_boss_combat_claimed=False, visual_review='pending')
        self.report['dungeon_pause_opener'] = 'ToggleMenuForWorld fixture: editor reserves viewport Escape for Stop PIE; menu navigation and closing use actual Slate'
        self.world = self.hero = self.pc = self.journey = self.director = self.terrain = self.inputs = None
        self.move_value = None
        self.move_action = unreal.load_asset('/Game/Input/Actions/IA_GamepadMove')
        self.switch_action = unreal.load_asset('/Game/Input/Actions/IA_GamepadSwitchTarget')
        self.closed = self.in_tick = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 1000
        self.steps = self.run()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.save()
        try:
            assert self.level.load_level(self.MAP)
            self.level.editor_request_begin_play()
        except Exception:
            self.finish(traceback.format_exc())
            raise

    def save(self):
        self.report['phase'] = self.phase
        self.path.write_text(json.dumps(self.report, ensure_ascii=False, indent=2), encoding='utf-8')

    def case(self, name, **values):
        self.report['cases'].append(dict(name=name, passed=True, **values))
        self.save()

    def finish(self, error=None):
        if self.closed:
            return
        self.closed = True
        if valid(self.inputs):
            self.inputs.inject_input_vector_for_action(self.move_action, unreal.Vector(), [], [])
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.cdo.set_editor_property('save_slot_name', self.old_slot)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.old_throttle)
        self.report.update(status='failed' if error else 'passed', error=error)
        self.save()
        if self.level.is_in_play_in_editor():
            self.level.editor_request_end_play()
        unreal.log('TIANQIONG_JOURNEY_PIE ' + json.dumps(self.report, ensure_ascii=False))

    def tick(self, _dt):
        if self.closed or self.in_tick:
            return
        self.in_tick = True
        try:
            assert time.monotonic() < self.deadline, 'Overall timeout: ' + self.phase
            if self.move_value is not None and valid(self.inputs):
                self.inputs.inject_input_vector_for_action(self.move_action, self.move_value, [], [])
            next(self.steps)
        except StopIteration:
            self.finish()
        except Exception:
            self.finish(traceback.format_exc())
        finally:
            self.in_tick = False

    def wait(self, predicate, phase, seconds=30):
        self.phase = phase
        self.save()
        until = time.monotonic() + seconds
        while not predicate():
            assert time.monotonic() < until, 'Timeout: ' + phase
            yield

    def delay(self, seconds):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            yield

    def refresh(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return None
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        self.director = unreal.AscendJourneyDirector.find_director(self.world)
        if not valid(self.hero) or not valid(self.director):
            return None
        library = unreal.get_default_object(unreal.load_class(None, '/Script/Engine.SubsystemBlueprintLibrary'))
        self.journey = library.call_method('GetGameInstanceSubsystem', args=(self.world, unreal.AscendJourneySubsystem.static_class()))
        self.terrain = next(iter(unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendJourneyTerrain)), None)
        self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
        self.build = self.hero.get_component_by_class(unreal.AscendBuildComponent)
        self.resources = self.hero.get_component_by_class(unreal.AscendElementResourceComponent)
        self.elements = self.hero.get_component_by_class(unreal.AscendElementComponent)
        self.inputs = library.call_method('GetLocalPlayerSubsystem', args=(self.pc, unreal.EnhancedInputLocalPlayerSubsystem.static_class()))
        self.widget = unreal.get_default_object(unreal.WidgetLibrary).call_method(
            'Create', args=(self.world, unreal.AscendAbilitySystemWidget.static_class(), self.pc))
        assert self.widget.initialize_ability_system_widget(unreal.AbilitySystemLibrary.get_ability_system_component(self.hero))
        return unreal.GameplayStatics.get_current_level_name(self.world, True)

    def ready(self, name):
        result = self.refresh() == name and self.journey.is_ready() and unreal.GameplayStatics.get_time_seconds(self.world) > 1.5
        if result and not unreal.GameplayStatics.is_game_paused(self.world):
            unreal.WidgetLibrary.set_input_mode_game_only(self.pc, False)
        return result

    def bind_dungeon(self):
        self.dungeon = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)[0]
        self.flow = self.dungeon.get_component_by_class(unreal.AscendRoguelikeRunComponent)

    def key(self, name):
        assert unreal.AscendBuildUITestLibrary.send_journey_key(name, True), ('Key down rejected', name)
        yield from self.delay(.06)
        assert unreal.AscendBuildUITestLibrary.send_journey_key(name, False), ('Key up rejected', name)
        yield from self.delay(.22)

    def gamepad_facing(self):
        self.inputs.inject_input_vector_for_action(self.switch_action, unreal.Vector(.4, 0, 0), [], [])
        yield from self.delay(.08)
        self.inputs.inject_input_vector_for_action(self.switch_action, unreal.Vector(), [], [])
        yield from self.delay(.08)

    def place(self, point, yaw=0):
        self.combat.cancel_attack()
        self.movement.stop_movement_immediately()
        self.hero.consume_movement_input_vector()
        if valid(self.terrain):
            point = self.terrain.get_ground_location(point)
        else:
            room = self.dungeon.get_editor_property('current_room_id')
            origin = self.dungeon.get_room_world_location(room)
            point = self.dungeon.get_room_surface_location(room, unreal.Vector2D(point.x-origin.x, point.y-origin.y))
        half = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        self.hero.set_actor_location(point + unreal.Vector(0, 0, half + 3), False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, yaw, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, yaw, 0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def stand(self, point_id):
        yield from self.gamepad_facing()
        self.place(self.director.get_point_world_location(point_id) + unreal.Vector(-150, 0, 0))
        yield from self.delay(.3)
        yield from self.wait(lambda: str(self.director.get_focused_point_id()) == point_id, 'focus_' + point_id, 5)

    def interact(self, point_id, key='E'):
        yield from self.stand(point_id)
        yield from self.key(key)

    def screenshot(self, label):
        path = Path(unreal.Paths.project_saved_dir(), 'Screenshots', 'Journey_' + self.run_id + '_' + label + '.png').resolve()
        assert unreal.AscendBuildUITestLibrary.capture_build_ui_screenshot(str(path)), label
        assert path.exists() and path.stat().st_size > 0
        self.report['screenshots'][label] = str(path)
        self.save()
        yield

    def vital_reset(self):
        assert abs(self.widget.get_current_health()-self.widget.get_max_health()) < .01
        assert abs(self.widget.get_current_mana()-10) < .01
        assert self.resources.get_stock() == 0 and not self.build.get_active_definition()
        assert not self.pc.is_move_input_ignored() and not unreal.GameplayStatics.is_game_paused(self.world)

    def at(self, point_id):
        return (self.hero.get_actor_location()-self.director.get_point_world_location(point_id)).length() < 250

    def walk_bridge(self, bridge, index):
        start = bridge.get_editor_property('start')
        end = bridge.get_editor_property('end')
        direction = (end-start).normal()
        yield from self.gamepad_facing()
        self.place(start-direction*250, (end-start).rotator().yaw)
        yield from self.delay(.4)
        before = self.widget.get_current_health()
        target = end + direction*220
        until = time.monotonic() + 25
        while unreal.Vector2D(self.hero.get_actor_location().x-target.x, self.hero.get_actor_location().y-target.y).length() > 110:
            assert time.monotonic() < until, 'Bridge movement did not reach end: ' + str(index)
            delta = target-self.hero.get_actor_location()
            length = max(1., (delta.x*delta.x+delta.y*delta.y)**.5)
            wanted = unreal.Vector(delta.x/length, delta.y/length, 0)
            rotation = self.pc.player_camera_manager.get_camera_rotation()
            forward = unreal.MathLibrary.get_forward_vector(unreal.Rotator(0, rotation.yaw, 0))
            right = unreal.MathLibrary.get_right_vector(unreal.Rotator(0, rotation.yaw, 0))
            self.move_value = unreal.Vector(wanted.dot(right), wanted.dot(forward), 0)
            yield
        self.move_value = None
        self.inputs.inject_input_vector_for_action(self.move_action, unreal.Vector(), [], [])
        yield from self.delay(.3)
        assert not self.movement.is_falling() and abs(self.widget.get_current_health()-before) < .01
        self.case('actual_bridge_movement_' + str(index), cm=(end-start).length())

    def clear_current_room(self):
        yield from self.wait(lambda: self.dungeon.get_alive_enemy_count() > 0, 'natural_encounter', 50)
        for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnemyCharacter):
            if enemy.actor_has_tag('SkyCityEncounterEnemy') and not enemy.is_dead():
                enemy.die()  # Flow fixture: natural spawner, no claim of defeating the boss in real combat.
        yield from self.wait(lambda: self.flow.get_screen() in (unreal.AscendBuildScreen.REWARD, unreal.AscendBuildScreen.RESULT), 'room_reward')
        if self.flow.get_screen() == unreal.AscendBuildScreen.REWARD:
            yield from self.delay(.35)
            assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
            yield from self.wait(lambda: not unreal.GameplayStatics.is_game_paused(self.world), 'reward_resume')

    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'chapter_start', 120)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.combat.profile.combat_style == unreal.AscendCombatProfileStyle.SABER
        assert not self.journey.can_descend() and not self.journey.has_flag('SkyCitySideHall')
        self.vital_reset()
        self.case('new_journey_starts_at_station', at_camp=self.at('Camp.WindwayStation'))
        yield from self.stand('Camp.WindwayStation')
        yield from self.screenshot('station')
        yield from self.key('E')
        assert self.director.get_menu().name == 'CAMP'
        assert not self.combat.is_attacking()
        yield from self.screenshot('station_menu')
        yield from self.key('Escape')
        self.case('camp_E_arbitration_and_menu')
        crystal = next(c for c in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendElementCrystal)
                       if c.get_editor_property('element') == unreal.AscendElement.FIRE)
        self.place(crystal.get_actor_location()+unreal.Vector(110,0,0))
        assert unreal.AscendElementCrystal.inject_interaction_input(self.world, True)
        yield from self.delay(.3)
        assert unreal.AscendElementCrystal.inject_interaction_input(self.world, False)
        yield from self.wait(lambda: self.journey.get_element() == unreal.AscendElement.FIRE, 'element_autosave', 5)
        disk = unreal.GameplayStatics.load_game_from_slot(self.slot, 0)
        assert disk.get_editor_property('element') == unreal.AscendElement.FIRE
        self.case('element_selection_autosaves_without_camp_interaction')
        yield from self.interact('Gate.MirrorTide', 'Gamepad_FaceButton_Bottom')
        assert not self.director.is_travelling() and not self.combat.is_attacking() and not self.journey.can_descend()
        yield from self.screenshot('sealed_descent')
        self.case('sealed_gate_A_does_not_attack')
        yield from self.interact('WindwayWest')
        assert self.journey.has_flag('WindwayWest') and not self.journey.can_descend()
        self.case('first_repair_saved_without_dungeon')
        yield from self.interact('Camp.SuspensionLookout')
        assert str(self.journey.get_active_camp_id()) == 'Camp.SuspensionLookout'
        yield from self.key('Escape')
        safe = self.hero.get_actor_location()
        yield from self.delay(.4)
        assert self.combat.request_attack(False)
        self.hero.set_actor_location(safe+unreal.Vector(20000,30000,-2500),False,True)
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from self.wait(lambda: abs(self.widget.get_current_health()-90) < .1, 'fall_recovery')
        assert (self.hero.get_actor_location()-safe).length() < 200 and not self.combat.is_attacking()
        self.case('fall_deducts_ten_percent_and_cancels_attack')
        yield from self.interact('SkyCitySideHall')
        yield from self.wait(lambda: self.ready('L_SkyCitySideHall'), 'dungeon_entry', 180)
        self.bind_dungeon()
        assert self.journey.has_active_dungeon_context()
        assert 5 <= len(self.dungeon.get_editor_property('rooms')) <= 7
        assert self.dungeon.get_editor_property('config').get_editor_property('floor_count') == 1
        yield from self.wait(lambda: self.build.get_active_definition() is not None, 'dungeon_build')
        first_seed = self.dungeon.get_editor_property('run_seed')
        self.case('authored_short_dungeon_entry', rooms=len(self.dungeon.get_editor_property('rooms')), seed=first_seed)
        assert unreal.AscendJourneyDirector.toggle_menu_for_world(self.world)
        yield from self.delay(.3)
        assert self.director.get_menu().name == 'PAUSE'
        yield from self.screenshot('withdraw_menu')
        yield from self.delay(.35)
        yield from self.key('Down')
        yield from self.key('Enter')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'withdraw_returns_to_entrance', 120)
        assert self.at('SkyCitySideHall') and not self.journey.has_flag('SkyCitySideHall')
        self.vital_reset()
        self.case('withdraw_returns_entrance_and_clears_build')
        yield from self.interact('SkyCitySideHall', 'Gamepad_FaceButton_Bottom')
        yield from self.wait(lambda: self.ready('L_SkyCitySideHall'), 'death_dungeon', 120)
        self.bind_dungeon()
        yield from self.wait(lambda: self.flow.is_handling_run(), 'death_build')
        assert first_seed != self.dungeon.get_editor_property('run_seed')
        self.hero.die()  # Death lifecycle fixture; not a combat-damage claim.
        yield from self.wait(lambda: self.flow.get_screen() == unreal.AscendBuildScreen.RESULT, 'death_result')
        yield from self.delay(.4)
        assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Down')
        assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'death_returns_active_camp', 120)
        assert self.at('Camp.SuspensionLookout') and not self.journey.has_flag('SkyCitySideHall')
        self.vital_reset()
        self.case('death_returns_active_camp_with_permanent_repair')
        yield from self.interact('SkyCitySideHall')
        yield from self.wait(lambda: self.ready('L_SkyCitySideHall'), 'victory_dungeon', 120)
        self.bind_dungeon()
        yield from self.wait(lambda: self.flow.is_handling_run(), 'victory_build')
        rooms = self.dungeon.get_editor_property('rooms')
        boss = next(i for i,r in enumerate(rooms) if r.get_editor_property('kind') == unreal.AscendSkyRoomKind.BOSS)
        parents = {0:None}; queue = [0]
        for node in queue:
            for neighbour in rooms[node].get_editor_property('neighbours'):
                if neighbour not in parents:
                    parents[neighbour] = node; queue.append(neighbour)
        route = []; node = boss
        while node is not None:
            route.append(node); node = parents[node]
        route.reverse()
        for room in route[1:]:
            assert self.dungeon.debug_visit_room(room)
            yield from self.clear_current_room()
        assert self.flow.get_screen() == unreal.AscendBuildScreen.RESULT
        assert self.journey.has_flag('SkyCitySideHall') and not self.journey.can_descend()
        yield from self.screenshot('dungeon_victory')
        yield from self.delay(.4)
        assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'victory_returns_entrance', 120)
        assert self.at('SkyCitySideHall') and self.journey.has_flag('SkyCitySideHall')
        self.vital_reset()
        self.case('first_clear_saved_and_success_returns_entrance')
        yield from self.interact('LiftEast', 'Gamepad_FaceButton_Bottom')
        assert self.journey.can_descend()
        self.case('two_repairs_plus_first_clear_unlocks_descent')
        yield from self.stand('Record.WindmillVillage')
        yield from self.screenshot('windmill_village')
        yield from self.key('M')
        assert self.director.is_expanded_map()
        yield from self.screenshot('chapter_map')
        yield from self.key('M')
        definition = self.terrain.get_editor_property('definition')
        for index,bridge in enumerate(definition.get_editor_property('bridges')):
            yield from self.walk_bridge(bridge,index)
        yield from self.interact('Gate.MirrorTide')
        yield from self.wait(lambda: self.ready('L_MirrorTideEntry'), 'actual_descent', 120)
        assert self.director.is_descent_map() and self.journey.can_descend()
        assert not self.terrain.is_walkable_location(unreal.Vector(50000,50000,0))
        yield from self.screenshot('mirror_tide_vista')
        self.case('actual_descent_to_bounded_mirror_tide_vista')
        yield from self.interact('Arrival.MirrorTide')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'return_from_vista', 120)
        assert self.at('Gate.MirrorTide') and self.journey.can_descend()
        self.case('return_from_lower_vista_to_open_gate')
        self.level.editor_request_end_play()
        yield from self.wait(lambda: self.editor.get_game_world() is None, 'end_first_session')
        yield from self.delay(.5)
        self.level.editor_request_begin_play()
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'fresh_session_disk_continue', 120)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.at('Camp.SuspensionLookout') and self.journey.can_descend()
        assert self.journey.has_flag('WindwayWest') and self.journey.has_flag('LiftEast') and self.journey.has_flag('SkyCitySideHall')
        assert self.elements.get_element() == unreal.AscendElement.FIRE
        assert not self.journey.has_active_dungeon_context()
        self.vital_reset()
        self.case('fresh_session_loads_permanent_progress_at_camp_without_run')
        yield from self.delay(.4)  # The newly recreated embedded PIE Slate hierarchy needs one layout pass.
        yield from self.key('Gamepad_Special_Right')
        yield from self.delay(.3)
        yield from self.key('Down'); yield from self.key('Down'); yield from self.key('Enter')
        assert self.director.get_menu().name == 'CONFIRM_NEW'
        yield from self.screenshot('new_journey_confirmation')
        yield from self.key('Escape')
        assert self.journey.can_descend()
        yield from self.key('Escape')
        self.case('new_journey_requires_confirmation_and_cancel_keeps_save')


old = getattr(unreal, '_tianqiong_journey_check', None)
assert old is None or old.closed
unreal._tianqiong_journey_check = TianqiongCheck()

