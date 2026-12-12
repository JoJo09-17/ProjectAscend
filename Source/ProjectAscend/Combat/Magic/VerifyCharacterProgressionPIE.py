"""Isolated real-GAS kill -> XP -> level-gated loot -> equipment -> disk continuation.

Uses transient enemies/player-attributed GAS damage, not manual combat. In-memory
0/100% drop boundary overrides are restored. Natural dungeon uses authored tuning.
"""
from pathlib import Path
import unreal

_base_path = Path(unreal.Paths.project_dir(), 'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py').resolve()
_base_source = _base_path.read_text(encoding='utf-8').partition('\n_previous =')[0]
_base = {'__name__': 'character_progression_fixtures'}
exec(compile(_base_source, str(_base_path), 'exec'), _base)


class CharacterProgressionCheck(_base['ScrollProgressionCheck']):
    def __init__(self):
        super().__init__('CharacterProgressionPIE.json')
        self.report['fixture'] = 'Transient enemies, real player-attributed GAS damage, restored 0/100% boundary overrides; natural dungeon with authored tuning; no manual combat claim'
        self.save()

    def hud(self):
        widgets = unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendCombatHUDWidget, False)
        hud = next(w for w in widgets if w.get_owning_player() == self.pc)
        hud.refresh_from_gameplay()
        assert hud.get_displayed_character_level() == self.book.get_character_level()
        assert hud.get_displayed_experience_in_level() == self.book.get_experience_in_level()
        assert hud.get_displayed_experience_to_next_level() == self.book.get_experience_to_next_level()
        assert abs(hud.get_displayed_experience_progress() - self.book.get_experience_fraction()) < .0001
        return hud

    def kill_fixture(self):
        enemy = unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
        assert enemy
        assert unreal.AscendMagicUITestLibrary.apply_player_progression_damage(enemy, 10000.)
        assert enemy.is_dead()
        enemy.destroy_actor()

    def assert_owned_levels(self):
        assert all(s.get_editor_property('required_level') <= self.book.get_character_level() for s in self.book.get_learned_scrolls())

    def owned(self):
        return sorted(str(s.get_editor_property('spell_id')) for s in self.book.get_learned_scrolls())

    def clear_current_room(self):
        yield from self.wait(lambda: self.dungeon.get_alive_enemy_count() > 0, 'natural_encounter', 50)
        before, expected = self.book.get_total_experience(), 0
        for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendEnemyCharacter):
            if enemy.actor_has_tag('SkyCityEncounterEnemy') and not enemy.is_dead():
                expected += self.profile.get_reward_experience(enemy.get_editor_property('character_reward_kind'))
                assert unreal.AscendMagicUITestLibrary.apply_player_progression_damage(enemy, 1000000.)
        assert self.book.get_total_experience() == before + expected
        self.assert_owned_levels()
        yield from self.wait(lambda: self.flow.get_screen() in (unreal.AscendBuildScreen.REWARD, unreal.AscendBuildScreen.RESULT), 'room_reward', 50)
        if self.flow.get_screen() == unreal.AscendBuildScreen.REWARD:
            yield from self.delay(.4)
            assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
            yield from self.wait(lambda: not unreal.GameplayStatics.is_game_paused(self.world), 'reward_resume')

    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'fresh_character', 150)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.book.get_editor_property('save_slot_name') == self.book_slot
        assert self.book.get_character_level() == 1 and self.book.get_total_experience() == 0
        assert self.learned_count() == 5
        self.profile = self.book.get_catalog().get_editor_property('progression_profile')
        fields = ('normal_experience', 'normal_drop_chance', 'elite_experience', 'elite_drop_chance', 'boss_experience', 'boss_drop_chance')
        self.original_tuning = {field: self.profile.get_editor_property(field) for field in fields}
        self.restore_settings += tuple((self.profile, field, value) for field, value in self.original_tuning.items())
        self.report['authored_tuning'] = self.original_tuning
        yield from self.stand('Camp.WindwayStation')
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        self.hud()
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
        self.select_scroll('flowing-fire-fan')
        self.book_key('Enter')
        assert self.slots() == ['ember-star', 'None', 'None']
        yield from self.screenshot('level_locked_scroll')
        self.book_key('Escape')
        self.case('Fresh Lv1 has five starters; high-level scroll cannot equip through real keyboard UI')

        self.profile.set_editor_property('normal_drop_chance', 0.)
        self.kill_fixture()
        assert self.book.get_total_experience() == 20 and self.learned_count() == 5
        self.hud()
        yield from self.delay(.2)
        yield from self.screenshot('yellow_experience_bar')
        enemy = unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
        enemy.die()
        assert self.book.get_total_experience() == 20
        enemy.destroy_actor()
        self.case('Player-attributed GAS kill awards XP and updates yellow HUD bar; direct Die awards nothing')

        self.profile.set_editor_property('normal_experience', 0)
        self.profile.set_editor_property('normal_drop_chance', 1.)
        for _ in range(5):
            self.kill_fixture()
        assert self.book.is_learned('ember-pocket') and self.learned_count() == 10
        assert self.book.is_learned('reed-breath')
        self.kill_fixture()
        assert self.learned_count() == 10 and self.book.get_character_level() == 1
        assert not self.book.is_learned('flame-ring')
        self.case('Even 100% drop chance cannot select over-level scrolls; empty eligible pool stays empty without duplicates')

        self.profile.set_editor_property('normal_experience', 100)
        self.profile.set_editor_property('normal_drop_chance', 0.)
        self.kill_fixture()
        assert self.book.get_total_experience() == 120 and self.book.get_character_level() == 2
        assert self.learned_count() == 10 and not self.book.is_learned('flame-ring')
        self.hud()
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
        self.select_scroll('flame-ring')
        self.book_key('Enter')
        assert self.slots() == ['ember-star', 'None', 'None']
        yield from self.screenshot('level_eligible_not_owned')
        self.book_key('Escape')
        self.case('Reaching Lv2 only admits flame-ring to pool; zero-probability kill does not teach or equip it')

        self.profile.set_editor_property('normal_experience', 0)
        self.profile.set_editor_property('normal_drop_chance', 1.)
        for _ in range(10):
            self.kill_fixture()
        assert self.book.is_learned('flame-ring') and self.learned_count() == 20
        self.assert_owned_levels()
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
        self.select_scroll('ember-star')
        self.book_key('Three')
        self.book_key('Enter')
        self.select_scroll('flame-ring')
        self.book_key('One')
        self.book_key('Enter')
        self.book_key('Tab')
        self.select_scroll('ember-pocket')
        self.book_key('Three')
        self.book_key('Enter')
        self.fire_slots, self.fire_passives = self.slots(), self.slots(True)
        assert self.fire_slots == ['flame-ring', 'None', 'ember-star']
        assert self.fire_passives == ['None', 'None', 'ember-pocket']
        assert self.elements.set_element(unreal.AscendElement.WIND)
        self.book_key('Tab')
        self.select_scroll('returning-windblade')
        self.book_key('Two')
        self.book_key('Enter')
        self.wind_slots = self.slots()
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert (self.slots(), self.slots(True)) == (self.fire_slots, self.fire_passives)
        yield from self.screenshot('dropped_scroll_loadout')
        self.book_key('Escape')
        for field, value in self.original_tuning.items():
            self.profile.set_editor_property(field, value)
        self.case('Actual drop permits equip; fire active/passive and wind active slots remain independent')

        before = self.learned_count()
        yield from self.interact('CloudOverlook')
        yield from self.interact('WindwayWest')
        assert self.learned_count() == before
        yield from self.interact('SkyCitySideHall')
        yield from self.wait(lambda: self.ready('L_SkyCitySideHall'), 'enter_dungeon', 180)
        self.bind_dungeon()
        yield from self.wait(lambda: self.flow.is_handling_run(), 'dungeon_started')
        rooms = self.dungeon.get_editor_property('rooms')
        boss = next(i for i, room in enumerate(rooms) if room.get_editor_property('kind') == unreal.AscendSkyRoomKind.BOSS)
        parents, queue = {0: None}, [0]
        for node in queue:
            for neighbour in rooms[node].get_editor_property('neighbours'):
                if neighbour not in parents:
                    parents[neighbour] = node
                    queue.append(neighbour)
        route, node = [], boss
        while node is not None:
            route.append(node)
            node = parents[node]
        for room in reversed(route[:-1]):
            assert self.dungeon.debug_visit_room(room)
            yield from self.clear_current_room()
        assert self.journey.get_completed_dungeon_runs() == 1
        self.saved_xp, self.saved_owned = self.book.get_total_experience(), self.owned()
        assert '角色等级' in str(self.flow.get_description())
        yield from self.screenshot('level_loot_victory')
        yield from self.delay(.4)
        assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'victory_return', 150)
        assert self.book.get_total_experience() == self.saved_xp and self.owned() == self.saved_owned
        assert self.journey.get_completed_dungeon_runs() == 1
        self.case('Natural dungeon awards authored kill XP; victory and return do not duplicate XP or batch-learn', total_experience=self.saved_xp, learned=self.saved_owned)

        assert self.elements.set_element(unreal.AscendElement.FIRE)
        self.level.editor_request_end_play()
        yield from self.wait(lambda: self.editor.get_game_world() is None, 'end_first_pie')
        yield from self.delay(.5)
        self.level.editor_request_begin_play()
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'disk_continue', 150)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.book.get_editor_property('save_slot_name') == self.book_slot
        assert self.book.get_total_experience() == self.saved_xp and self.owned() == self.saved_owned
        assert (self.slots(), self.slots(True)) == (self.fire_slots, self.fire_passives)
        assert self.elements.set_element(unreal.AscendElement.WIND)
        assert self.slots() == self.wind_slots
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        self.hud()
        yield from self.delay(.2)
        yield from self.screenshot('experience_disk_continue')
        self.case('New PIE game instance restores XP, acquired scrolls, element and independent loadouts from disk')


_previous = getattr(unreal, '_character_progression_check', None)
assert _previous is None or _previous.closed
unreal._character_progression_check = CharacterProgressionCheck()
