"""SkyCity build-loop regression. Execute via Scripts/RunEditorPython.py.

Creates one PIE and uses the authored Saber, Fire selection and natural SkyCity
encounter spawner. Enemy.Die and DebugVisitRoom are explicit flow fixtures.
Paused selection/confirmation routes real Slate key and analog events through
the modal's actual focus; this is not physical-gamepad or real-sword acceptance.
All temporary catalog/build objects belong to the PIE dungeon. No DA,
Blueprint, map or authored balance setting is edited.
"""
import datetime
import json
import time
import traceback
from pathlib import Path

import unreal


def ember_valid(value):
    try:
        return value is not None and unreal.SystemLibrary.is_valid(value)
    except (TypeError, ReferenceError):
        return False


class EmberRunFlowCheck:
    HUB = '/Game/Maps/StarterMap'
    SKY = '/Game/Maps/SkyCity/L_SkyCity'
    SEED = 1092471260

    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'End the current PIE before build-flow QA.'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.old_throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.run_id = datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
        self.path = Path(unreal.Paths.project_saved_dir(), 'EmberRunFlowPIE.json').resolve()
        self.report = {'status': 'running', 'run_id': self.run_id, 'asset_mutations': False,
            'seed_requested': self.SEED, 'cases': [], 'room_clear_callbacks': [], 'slate_events': [],
            'drivers': ['Normal Fire crystal TryInteract where present; otherwise PIE-only SetElement(Fire)',
                'SaveForLevelTravel + OpenLevel with fixed QA seed',
                'DebugVisitRoom -> authored natural encounter spawner -> Enemy.Die fixture',
                'Actual FSlateApplication key/analog events into focused paused build modals; native desktop input is never sent'],
            'actual_blade_combat_claimed': False, 'physical_gamepad_claimed': False}
        self.dirty_before = self.dirty()
        self.world = self.pc = self.hero = self.dungeon = self.flow = self.build = self.widget = None
        self.closed = False
        self.in_tick = False
        self.phase = 'startup'
        self.deadline = time.monotonic() + 600.
        self.phase_deadline = time.monotonic() + 90.
        self.next_tick = 0.
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.save()
        self.level.editor_request_begin_play()

    def dirty(self):
        return sorted(p.get_path_name() for p in (
            list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
            + list(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())))

    def save(self):
        self.report['phase'] = self.phase
        self.path.write_text(json.dumps(self.report, indent=2, ensure_ascii=False), encoding='utf-8')

    def case(self, name, **details):
        self.report['cases'].append({'name': name, 'passed': True, **details})
        self.save()

    def phase_to(self, phase, timeout=75.):
        self.phase = phase
        self.phase_deadline = time.monotonic() + timeout
        self.phase_ready_after = time.monotonic() + .35
        self.save()

    def dialog(self):
        dialogs = [widget for widget in unreal.WidgetLibrary.get_all_widgets_of_class(
            self.world, unreal.AscendBuildWidget, False) if widget.is_in_viewport()]
        assert len(dialogs) == 1, ('Expected exactly one live build modal', self.phase, len(dialogs))
        return dialogs[0]

    def capture_ui(self, name):
        shots = self.report.setdefault('screenshots', {})
        if name in shots:
            return True
        pending = getattr(self, 'pending_ui_shot', None)
        if pending is None:
            target = Path(unreal.Paths.project_saved_dir(), 'Screenshots', 'EmberFlow_' + self.report['run_id'] + '_' + name + '.png').resolve()
            target.parent.mkdir(parents=True, exist_ok=True)
            self.pending_ui_shot = (name, target, time.monotonic())
            accepted = unreal.AscendBuildUITestLibrary.capture_build_ui_screenshot(str(target))
            self.report.setdefault('offscreen_screenshot_results', {})[name] = bool(accepted)
            return False
        shot_name, target, started = pending
        assert shot_name == name
        assert time.monotonic() - started < 12., 'UI screenshot did not complete: ' + name
        if not target.exists():
            return False
        shots[name] = str(target)
        self.pending_ui_shot = None
        self.save()
        return True

    def press(self, key):
        accepted = bool(unreal.AscendBuildUITestLibrary.press_build_ui_key(key))
        self.report['slate_events'].append({'phase': self.phase, 'kind': 'key_down_up', 'key': key,
                                           'validated_focus_and_dispatched': accepted})
        self.save()
        assert accepted, ('Slate input rejected: missing/wrong PIE modal or viewport focus', self.phase, key)

    def analog(self, key, value):
        accepted = bool(unreal.AscendBuildUITestLibrary.send_build_ui_analog(key, value))
        self.report['slate_events'].append({'phase': self.phase, 'kind': 'analog', 'key': key,
                                           'value': value, 'validated_focus_and_dispatched': accepted})
        self.save()
        assert accepted, ('Slate analog rejected: modal does not own focus', self.phase, key, value)

    def refresh_world(self):
        self.world = self.editor.get_game_world()
        if not self.world:
            return None
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.hero = self.pc.get_controlled_pawn() if self.pc else None
        return unreal.GameplayStatics.get_current_level_name(self.world, True)

    def bind_sky(self):
        dungeons = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)
        if len(dungeons) != 1 or not isinstance(self.hero, unreal.AscendPlayerCharacter):
            return False
        self.dungeon = dungeons[0]
        self.flow = self.dungeon.get_component_by_class(unreal.AscendRoguelikeRunComponent)
        self.build = self.hero.get_component_by_class(unreal.AscendBuildComponent)
        return bool(self.flow and self.build and self.flow.is_handling_run() and self.build.get_active_definition())

    def vitals(self):
        if not self.widget or self.widget.get_owner_ability_system_component() != unreal.AbilitySystemLibrary.get_ability_system_component(self.hero):
            self.widget = unreal.get_default_object(unreal.WidgetLibrary).call_method(
                'Create', args=(self.world, unreal.AscendAbilitySystemWidget.static_class(), self.pc))
            assert self.widget.initialize_ability_system_widget(unreal.AbilitySystemLibrary.get_ability_system_component(self.hero))
        return {'health': self.widget.get_current_health(), 'max_health': self.widget.get_max_health(),
                'mana': self.widget.get_current_mana(), 'max_mana': self.widget.get_max_mana()}

    def enter_sky_from_fire_hub(self, method):
        elements = self.hero.get_component_by_class(unreal.AscendElementComponent)
        assert elements.get_element() == unreal.AscendElement.FIRE and elements.save_for_level_travel()
        self.case('hub_fire_selection', method=method, profile=self.hub_profile)
        self.phase_to('first_sky', 120.)
        unreal.GameplayStatics.open_level(self.world, self.SKY, True,
            'ReturnMap=' + self.HUB + '?RunSeed=' + str(self.SEED))

    def ranks(self):
        return {str(key): int(value) for key, value in self.build.get_owned_ranks().items()}

    def jump_state(self):
        movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        position = self.hero.get_actor_location()
        return {'game_time': unreal.GameplayStatics.get_time_seconds(self.world),
                'z': position.z, 'velocity_z': self.hero.get_velocity().z,
                'falling': movement.is_falling(),
                'pressed_jump': self.hero.get_editor_property('pressed_jump'),
                'was_jumping': self.hero.get_editor_property('was_jumping'),
                'jump_count': self.hero.get_editor_property('jump_current_count')}

    def assert_fresh(self):
        assert self.build.get_active_definition(), 'Fresh run did not activate its matching core.'
        assert not self.ranks(), 'Old upgrade ranks survived a fresh run.'
        assert not unreal.GameplayStatics.is_game_paused(self.world), 'Fresh single-build run is paused.'
        values = self.vitals()
        assert abs(values['health'] - values['max_health']) < .001, ('Not full health', values)
        scene_profile = self.build.get_active_definition().get_editor_property('scene_resource_profile')
        expected_mana = 10. if scene_profile else 0.
        assert abs(values['mana'] - expected_mana) < .001, ('New run did not reset Mana', values, expected_mana)
        return values

    def on_room_cleared(self, room_id):
        self.report['room_clear_callbacks'].append(int(room_id))

    def begin_transient_catalog_check(self):
        self.original_catalog = self.flow.get_editor_property('catalog')
        definition = self.build.get_active_definition()
        self.original_build_id = str(definition.get_editor_property('build_id'))
        duplicate = unreal.new_object(type(definition), outer=self.dungeon, name='QA_SecondFireBuild')
        for name in ('display_name', 'description', 'combat_style', 'element', 'runtime_class', 'upgrades', 'scene_resource_profile',
                     'max_stacks', 'detonation_stacks', 'mark_duration', 'damage_per_stack', 'blast_radius',
                     'blast_push_speed', 'dodge_followup_duration', 'skill_cooldown_refund', 'echo_delay',
                     'echo_damage_scale', 'burst_material'):
            duplicate.set_editor_property(name, definition.get_editor_property(name))
        duplicate.set_editor_property('build_id', 'QA.SecondSaberFire')
        duplicate.set_editor_property('display_name', 'QA 同职业同元素第二流派')
        catalog = unreal.new_object(unreal.AscendBuildCatalog, outer=self.dungeon, name='QA_TemporaryCatalog')
        choices = [definition]
        for index in range(6):
            extra = unreal.new_object(type(definition), outer=self.dungeon, name='QA_FireBuild_' + str(index))
            for field in ('description', 'combat_style', 'element', 'runtime_class', 'upgrades', 'scene_resource_profile',
                          'max_stacks', 'detonation_stacks', 'mark_duration', 'damage_per_stack', 'blast_radius',
                          'blast_push_speed', 'dodge_followup_duration', 'skill_cooldown_refund', 'echo_delay',
                          'echo_damage_scale', 'burst_material'):
                extra.set_editor_property(field, definition.get_editor_property(field))
            extra.set_editor_property('build_id', 'QA.SaberFire.' + str(index))
            extra.set_editor_property('display_name', 'QA 火系候选 ' + str(index + 2))
            choices.append(extra)
        choices.append(duplicate)
        catalog.set_editor_property('builds', choices)
        self.catalog_navigation_done = False
        self.flow.reset_run()
        self.flow.set_editor_property('catalog', catalog)
        self.flow.try_initialize_for_pawn(self.hero)
        assert self.flow.get_screen() == unreal.AscendBuildScreen.BUILD_SELECTION
        assert self.flow.get_entry_count() == 8 and unreal.GameplayStatics.is_game_paused(self.world)
        self.phase_to('catalog_choice')

    def finish_transient_catalog_check(self):
        if not self.catalog_navigation_done:
            assert self.dialog().get_selected_index() == 0
            for index in range(7):
                self.press('Gamepad_DPad_Down')
                assert self.dialog().get_selected_index() == index + 1
            self.catalog_navigation_done = True
            self.phase_ready_after = time.monotonic() + .4
            return False
        assert self.dialog().get_selected_index() == 7, 'Mouse hover overrode the gamepad selection.'
        assert self.dialog().get_choice_scroll_offset() > 0., 'The eighth build did not scroll into view.'
        if not self.capture_ui('multiple_fire_scrolled'):
            return False
        assert self.dialog().is_selected_choice_fully_visible(), 'The selected build card is clipped.'
        self.press('Gamepad_FaceButton_Bottom')
        assert str(self.build.get_active_definition().get_editor_property('build_id')) == 'QA.SecondSaberFire'
        assert not unreal.GameplayStatics.is_game_paused(self.world)
        self.flow.reset_run()
        self.flow.set_editor_property('catalog', self.original_catalog)
        self.flow.try_initialize_for_pawn(self.hero)
        assert str(self.build.get_active_definition().get_editor_property('build_id')) == self.original_build_id
        self.case('same_profession_element_multiple_builds', choices=8, selected='QA.SecondSaberFire',
            restored_original=self.original_build_id, confirmation='Actual Slate DPad + A',
            fixture='PIE-only duplicate definition checks selection plumbing; no second gameplay build is claimed')
        return True

    def clear_natural_enemies(self):
        enemies = [a for a in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnemyCharacter)
                   if a.actor_has_tag('SkyCityEncounterEnemy') and not a.is_dead()]
        assert enemies and self.dungeon.get_alive_enemy_count() == len(enemies), 'Natural encounter did not finish spawning.'
        for enemy in enemies:
            controller = enemy.get_controller()
            if ember_valid(controller):
                controller.stop_movement()
                controller.set_actor_tick_enabled(False)
            if isinstance(enemy, unreal.AscendSlimeCharacter):
                enemy.cancel_slime_attack()
            enemy.die()
        return [enemy.get_path_name() for enemy in enemies]

    def close(self, error=None):
        if self.closed:
            return
        self.closed = True
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground', self.old_throttle)
        self.report['new_dirty_packages'] = sorted(set(self.dirty()) - set(self.dirty_before))
        if self.report['new_dirty_packages'] and error is None:
            error = 'QA dirtied authored assets: ' + repr(self.report['new_dirty_packages'])
        self.report.update(status='failed' if error else 'passed', error=error)
        self.save()
        if self.level.is_in_play_in_editor():
            unreal.GameplayStatics.set_game_paused(self.world, False)
            self.level.editor_request_end_play()
        print('EMBER_RUN_FLOW_PIE', self.report['status'], error)

    def tick(self, delta):
        if self.closed or self.in_tick:
            return
        self.in_tick = True
        try:
            wall = time.monotonic()
            assert wall < self.deadline and wall < self.phase_deadline, 'Timeout in ' + self.phase
            if self.phase == 'reward_postconfirm':
                self.report['reward_jump_samples'].append(self.jump_state())
            if wall < self.next_tick:
                return
            self.next_tick = wall + .1
            name = self.refresh_world()
            if self.phase == 'startup':
                if self.world:
                    self.phase_to('hub', 90.)
                    unreal.GameplayStatics.open_level(self.world, self.HUB)
                return
            assert self.level.is_in_play_in_editor(), 'PIE ended before flow QA completed.'
            if not name or not self.hero:
                return
            if self.phase == 'hub' and name == 'StarterMap':
                if unreal.GameplayStatics.get_time_seconds(self.world) < 1.5:
                    return
                profile = self.hero.get_resolved_character_profile().get_editor_property('combat_profile')
                assert profile.get_editor_property('combat_style') == unreal.AscendCombatProfileStyle.SABER, 'Authored hub default is not Saber; QA never swaps professions.'
                self.hub_profile = profile.get_path_name()
                elements = self.hero.get_component_by_class(unreal.AscendElementComponent)
                crystals = [c for c in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendElementCrystal)
                            if c.get_editor_property('element') == unreal.AscendElement.FIRE]
                method = 'PIE-only SetElement(Fire), because hub has no Fire crystal'
                if crystals:
                    crystal = crystals[0]
                    self.hero.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
                    self.hero.set_actor_location(crystal.get_actor_location() + unreal.Vector(110, 0, 95), False, True)
                    assert crystal.is_in_interaction_range(self.hero)
                    assert unreal.AscendElementCrystal.inject_interaction_input(self.world, True)
                    self.phase_to('hub_fire_input')
                    return
                else:
                    assert elements.set_element(unreal.AscendElement.FIRE)
                self.enter_sky_from_fire_hub(method)
            elif self.phase == 'hub_fire_input':
                if wall < self.phase_ready_after:
                    return
                assert unreal.AscendElementCrystal.inject_interaction_input(self.world, False)
                assert not self.hero.get_component_by_class(unreal.CharacterMovementComponent).is_falling(), 'Crystal A interaction leaked into Jump'
                self.enter_sky_from_fire_hub('Authored Fire crystal, actual Enhanced Input IA_Jump/A Started, no jump leak')
            elif self.phase == 'first_sky' and name == 'L_SkyCity':
                if not self.bind_sky():
                    return
                assert self.dungeon.get_editor_property('run_seed') == self.SEED
                definition = self.build.get_active_definition()
                self.build_name = str(definition.get_editor_property('display_name'))
                self.build_id = str(definition.get_editor_property('build_id'))
                hud = unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendSkyCityHUD, False)
                if not hud:
                    return
                hint = str(hud[0].get_build_hint_text())
                assert self.build_name in hint and 'I' in hint and 'Menu' in hint, ('Missing active build hint', hint)
                self.case('matching_core_auto_starts_and_hud', build_id=self.build_id, hint=hint, vitals=self.assert_fresh())
                self.previous_cursor = self.pc.get_editor_property('show_mouse_cursor')
                self.flow.toggle_build_view()
                assert self.flow.get_screen() == unreal.AscendBuildScreen.BUILD_VIEW
                assert unreal.GameplayStatics.is_game_paused(self.world) and self.flow.is_blocking_progress()
                assert self.flow.get_entry_count() == 1 and self.build_name in str(self.flow.get_description())
                self.phase_to('inspect_close')
            elif self.phase == 'inspect_close':
                if wall < self.phase_ready_after:
                    return
                if not self.capture_ui('build_view'):
                    return
                self.press('Gamepad_FaceButton_Right')
                assert self.flow.get_screen() == unreal.AscendBuildScreen.NONE
                assert not unreal.GameplayStatics.is_game_paused(self.world) and not self.flow.is_blocking_progress()
                assert self.pc.get_editor_property('show_mouse_cursor') == self.previous_cursor
                self.case('build_view_pause_and_restore', cursor_restored=self.previous_cursor, close='Actual Slate B')
                self.begin_transient_catalog_check()
            elif self.phase == 'catalog_choice':
                if wall < self.phase_ready_after:
                    return
                if not self.capture_ui('multiple_fire_builds'):
                    return
                if not self.finish_transient_catalog_check():
                    return
                self.dungeon.on_room_cleared.add_callable(self.on_room_cleared)
                self.room = 1
                rooms = self.dungeon.get_editor_property('rooms')
                assert rooms[self.room].get_editor_property('kind') in (unreal.AscendSkyRoomKind.COMBAT, unreal.AscendSkyRoomKind.ELITE)
                assert self.dungeon.debug_visit_room(self.room)
                self.phase_to('combat_spawn', 120.)
            elif self.phase == 'combat_spawn':
                room = self.dungeon.get_editor_property('rooms')[self.room]
                state = room.get_editor_property('state')
                assert state != unreal.AscendSkyRoomState.FAILED, self.dungeon.get_run_summary()
                if state != unreal.AscendSkyRoomState.FIGHTING:
                    return
                # DebugVisitRoom starts 150cm above the floor. Let movement establish
                # a stable floor before Die opens the paused reward in this fixture.
                movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                if not hasattr(self, 'clear_ground_fixture'):
                    half_height = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
                    self.hero.set_actor_location(self.dungeon.get_room_clearing_location(self.room) + unreal.Vector(0, 0, half_height + 3), False, True)
                    movement.stop_movement_immediately()
                    movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                    self.clear_ground_fixture = True
                    self.clear_ground_stable_since = None
                if movement.is_falling() or abs(self.hero.get_velocity().z) > 5.:
                    self.clear_ground_stable_since = None
                    return
                if self.clear_ground_stable_since is None:
                    self.clear_ground_stable_since = wall
                if wall - self.clear_ground_stable_since < .4:
                    return
                self.report['before_clear_jump_state'] = self.jump_state()
                self.killed_enemies = self.clear_natural_enemies()
                self.phase_to('reward', 45.)
            elif self.phase == 'reward':
                if self.flow.get_screen() != unreal.AscendBuildScreen.REWARD:
                    return
                if not self.capture_ui('reward'):
                    return
                if wall < self.phase_ready_after:
                    return
                assert self.room in self.report['room_clear_callbacks'], 'Normal OnRoomCleared was not broadcast.'
                assert unreal.GameplayStatics.is_game_paused(self.world) and self.flow.is_blocking_progress()
                assert 2 <= self.flow.get_entry_count() <= 3, 'Authored first reward lacks enough choices to verify real navigation.'
                neighbors = self.dungeon.get_editor_property('rooms')[self.room].get_editor_property('neighbours')
                assert all(not self.dungeon.can_use_island_portal(self.room, int(n)) for n in neighbors if int(n) >= 0)
                self.press('Gamepad_FaceButton_Right')
                self.press('Escape')
                assert self.flow.get_screen() == unreal.AscendBuildScreen.REWARD, 'Mandatory reward could be skipped.'
                before = self.ranks()
                offers = [{'id': str(u.get_editor_property('upgrade_id')), 'title': str(self.flow.get_entry_title(i)),
                           'description': str(self.flow.get_entry_description(i))}
                          for i, u in enumerate(self.build.get_current_offers())]
                initial_index = self.dialog().get_selected_index()
                self.press('Gamepad_DPad_Down')
                dpad_index = self.dialog().get_selected_index()
                assert dpad_index == (initial_index + 1) % len(offers), 'DPad did not move reward highlight.'
                self.analog('Gamepad_LeftY', 0.)
                self.analog('Gamepad_LeftY', -1.)
                analog_index = self.dialog().get_selected_index()
                assert analog_index == (dpad_index + 1) % len(offers), 'Left-stick did not move reward highlight.'
                self.analog('Gamepad_LeftY', 0.)
                selected_id = offers[analog_index]['id']
                movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                self.reward_before_position_z = self.hero.get_actor_location().z
                self.reward_before_falling = movement.is_falling()
                self.reward_before_jump = self.jump_state()
                self.report['reward_jump_before'] = self.reward_before_jump
                self.report['reward_jump_samples'] = []
                self.press('Gamepad_FaceButton_Bottom')
                after = self.ranks()
                assert after.get(selected_id, 0) == before.get(selected_id, 0) + 1
                assert sum(after.values()) == sum(before.values()) + 1
                assert not self.flow.choose_entry(0), 'A repeated confirmation claimed another reward.'
                assert self.flow.was_room_rewarded(self.room) and self.flow.get_reward_count() == 1
                assert not unreal.GameplayStatics.is_game_paused(self.world) and not self.flow.is_blocking_progress()
                self.reward_record = {'fixture_killed': self.killed_enemies, 'offers': offers,
                    'before': before, 'after': after, 'room': self.room, 'selected_index': analog_index,
                    'navigation': {'before': initial_index, 'after_dpad': dpad_index, 'after_analog': analog_index},
                    'confirmation': 'Actual paused Slate A after >0.18s debounce', 'B_and_Escape_cannot_skip': True}
                self.phase_to('reward_postconfirm', 30.)
            elif self.phase == 'reward_postconfirm':
                if wall < self.phase_ready_after:
                    return
                movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                assert not combat.is_attacking() and not self.hero.is_ranged_attacking(), 'UI confirmation leaked into an attack.'
                delta_z = self.hero.get_actor_location().z - self.reward_before_position_z
                sample = self.jump_state()
                self.report['reward_jump_after'] = sample
                self.save()  # Preserve trajectory evidence even when an assertion fails.
                assert all(not s['pressed_jump'] and not s['was_jumping']
                           and s['jump_count'] <= self.reward_before_jump['jump_count']
                           for s in self.report['reward_jump_samples'] + [sample]), 'UI confirmation reached Character jump input/state.'
                assert self.hero.get_velocity().z < 50., 'UI A confirmation produced a jump impulse.'
                if not self.reward_before_falling:
                    assert not movement.is_falling() and delta_z < 5., 'UI confirmation leaked into a jump.'
                self.reward_record['post_confirm'] = {'falling': movement.is_falling(), 'delta_z_cm': delta_z,
                                                     'velocity_z': self.hero.get_velocity().z, 'attacking': combat.is_attacking()}
                assert self.dungeon.debug_visit_room(self.room)
                assert self.flow.get_screen() == unreal.AscendBuildScreen.NONE and self.flow.get_reward_count() == 1
                assert self.dungeon.get_alive_enemy_count() == 0, 'Cleared room respawned enemies.'
                self.case('natural_clear_reward_once_and_portal_guard', **self.reward_record)
                rooms = self.dungeon.get_editor_property('rooms')
                self.boss_room = next(i for i, room in enumerate(rooms) if room.get_editor_property('kind') == unreal.AscendSkyRoomKind.BOSS)
                assert self.dungeon.debug_visit_room(self.boss_room)
                self.phase_to('boss_spawn', 120.)
            elif self.phase == 'boss_spawn':
                state = self.dungeon.get_editor_property('rooms')[self.boss_room].get_editor_property('state')
                assert state != unreal.AscendSkyRoomState.FAILED, self.dungeon.get_run_summary()
                if state != unreal.AscendSkyRoomState.FIGHTING:
                    return
                self.killed_bosses = self.clear_natural_enemies()
                self.phase_to('victory', 45.)
            elif self.phase == 'victory':
                if self.flow.get_screen() != unreal.AscendBuildScreen.RESULT:
                    return
                if not self.capture_ui('victory'):
                    return
                if wall < self.phase_ready_after:
                    return
                summary = str(self.flow.get_run_summary())
                assert self.dungeon.get_editor_property('run_complete') and self.boss_room in self.report['room_clear_callbacks']
                assert self.build_name in summary and '引爆' in summary
                assert not self.build.get_active_definition() and not self.ranks(), 'Settlement did not clear live build effects/ranks.'
                assert self.flow.get_entry_count() == 2 and unreal.GameplayStatics.is_game_paused(self.world)
                self.case('boss_clear_victory_snapshot', fixture_killed=self.killed_bosses, summary=summary)
                self.previous_pawn = self.hero
                self.previous_seed = self.dungeon.get_editor_property('run_seed')
                self.phase_to('restart_travel', 120.)
                assert self.dialog().get_selected_index() == 0
                self.press('Enter')
                self.widget = None
            elif self.phase == 'restart_travel' and name == 'L_SkyCity':
                if self.hero == self.previous_pawn or not self.bind_sky():
                    return
                seed = self.dungeon.get_editor_property('run_seed')
                assert seed > 0 and seed != self.previous_seed
                assert self.flow.get_reward_count() == 0
                assert self.hero.get_component_by_class(unreal.AscendElementComponent).get_element() == unreal.AscendElement.FIRE
                self.case('restart_new_seed_pawn_and_clean_build', previous_seed=self.previous_seed, seed=seed,
                    new_pawn=self.hero.get_path_name(), old_pawn_valid=ember_valid(self.previous_pawn), vitals=self.assert_fresh())
                self.previous_pawn = None
                self.hero.die()
                self.phase_to('death_result', 30.)
            elif self.phase == 'death_result':
                if self.flow.get_screen() != unreal.AscendBuildScreen.RESULT:
                    return
                if not self.capture_ui('death'):
                    return
                if wall < self.phase_ready_after:
                    return
                summary = str(self.flow.get_run_summary())
                assert self.hero.is_dead() and not self.dungeon.get_editor_property('run_complete')
                assert self.build_name in summary and '引爆' in summary
                assert not self.build.get_active_definition() and not self.ranks()
                assert unreal.GameplayStatics.is_game_paused(self.world)
                self.case('death_result_snapshot_before_pawn_travel', summary=summary)
                self.phase_to('return_city', 90.)
                assert self.dialog().get_selected_index() == 0
                self.press('Gamepad_DPad_Down')
                assert self.dialog().get_selected_index() == 1
                self.press('Gamepad_FaceButton_Bottom')
                self.widget = None
            elif self.phase == 'return_city' and name == 'StarterMap':
                if unreal.GameplayStatics.get_time_seconds(self.world) < 1.:
                    return
                assert not unreal.GameplayStatics.is_game_paused(self.world)
                assert not unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)
                build = self.hero.get_component_by_class(unreal.AscendBuildComponent)
                assert not build.get_active_definition() and not build.get_owned_ranks()
                assert self.hero.get_component_by_class(unreal.AscendElementComponent).get_element() == unreal.AscendElement.FIRE
                self.case('result_returns_to_original_city', map=name, element='Fire', new_pawn=self.hero.get_path_name())
                self.close()
        except Exception:
            self.close(traceback.format_exc())
        finally:
            self.in_tick = False  # shot showui can pump nested Slate callbacks.


previous_ember_flow = getattr(unreal, '_ember_run_flow_check', None)
assert previous_ember_flow is None or previous_ember_flow.closed, 'Another Ember flow QA is still running.'
unreal._ember_run_flow_check = EmberRunFlowCheck()
