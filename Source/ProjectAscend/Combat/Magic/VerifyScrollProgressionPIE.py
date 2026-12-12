"""Real dungeon -> unlock -> element loadout -> new PIE session acceptance.

Both saves use independent unique profiles. Personal saves are hash-checked and never replaced.
Repositioning, DebugVisitRoom and Enemy.Die are flow fixtures, not combat/feel claims.
The actual entrance, boss-clear callback, result return and disk reload are exercised.
"""
import ast
import hashlib
import json
import time
import traceback
import uuid
from pathlib import Path
import unreal

# Reuse the existing real Slate / Journey interaction fixtures without starting
# their separate chapter test or changing that script's user-facing entry point.
_fixture_path = Path(unreal.Paths.project_dir(), 'Scripts/VerifyTianqiongJourneyPIE.py').resolve()
_tree = ast.parse(_fixture_path.read_text(encoding='utf-8'))
_definitions = [node for node in _tree.body if isinstance(node, (ast.Import, ast.ImportFrom, ast.ClassDef, ast.FunctionDef))]
_fixture = {'__name__': 'scroll_progression_journey_fixtures'}
exec(compile(ast.Module(body=_definitions, type_ignores=[]), str(_fixture_path), 'exec'), _fixture)


class ScrollProgressionCheck(_fixture['TianqiongCheck']):
    def __init__(self, report_name='ScrollProgressionPIE.json'):
        assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
        self.book_cdo = unreal.get_default_object(unreal.AscendSpellbookSubsystem)
        self.original_book_slot = self.book_cdo.get_editor_property('save_slot_name')
        self.book_slot = 'ScrollProgressionPIE_' + uuid.uuid4().hex
        self.personal_hashes = self.hash_personal_saves()
        journey_cdo = unreal.get_default_object(unreal.AscendJourneySubsystem)
        performance = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        # Capture every setting before the parent can modify any of them. Its
        # own exception handler starts only after several initialization steps.
        self.restore_settings = (
            (self.book_cdo, 'save_slot_name', self.original_book_slot),
            (journey_cdo, 'save_slot_name', journey_cdo.get_editor_property('save_slot_name')),
            (performance, 'bThrottleCPUWhenNotForeground', performance.get_editor_property('bThrottleCPUWhenNotForeground')),
        )
        self.finishing = self.closed = False
        self.finish_error = None
        try:
            self.book_cdo.set_editor_property('save_slot_name', self.book_slot)
            super().__init__(report_name)
            self.report.update(spellbook_slot=self.book_slot, personal_save_hashes=self.personal_hashes,
                               fixture='Real dungeon entrance and boss-clear/return flow; player reposition, DebugVisitRoom and Enemy.Die fixtures')
            self.save()
        except Exception:
            error = traceback.format_exc()
            if getattr(self, 'handle', None) is not None:
                # The callback retains this object even if construction raises.
                # Keep unique defaults until pending/active PIE has shut down.
                self.finish(error)
            else:
                self.finish_error = error
                self.closed = True
                self.restore_defaults()
            raise

    def note_error(self, error):
        self.finish_error = (self.finish_error + '\n' if self.finish_error else '') + str(error)

    def restore_defaults(self):
        # One failed reflection write must not prevent restoring the other CDO
        # or the performance setting. This also works before parent init ends.
        for obj, name, value in self.restore_settings:
            try:
                obj.set_editor_property(name, value)
            except Exception:
                self.note_error('Restore ' + name + ': ' + traceback.format_exc())

    @staticmethod
    def hash_personal_saves():
        result = {}
        for name in ('ProjectAscendJourney.sav', 'ProjectAscendSpellbook.sav'):
            path = Path(unreal.Paths.project_saved_dir(), 'SaveGames', name)
            result[name] = hashlib.sha256(path.read_bytes()).hexdigest() if path.exists() else None
        return result

    def refresh(self):
        name = super().refresh()
        if name:
            self.magic = self.hero.get_component_by_class(unreal.AscendMagicScrollComponent)
            self.book = self.magic.get_spellbook() if self.magic else None
        return name

    def slots(self, passive=False):
        getter = self.book.get_passive_scroll_for_slot if passive else self.book.get_scroll_for_slot
        return [str(getter(i).get_editor_property('spell_id')) if getter(i) else 'None' for i in (1, 2, 3)]

    def learned_count(self):
        return len(self.book.get_learned_scrolls())

    def book_key(self, key):
        assert unreal.AscendMagicUITestLibrary.press_spellbook_key(key), key

    def select_scroll(self, spell_id):
        dialog = next(w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendSpellbookWidget, False) if w.is_in_viewport())
        ids = [str(i) for i in dialog.get_visible_scroll_ids()]
        assert spell_id in ids, (spell_id, ids)
        current = ids.index(str(dialog.get_selected_scroll_id()))
        for _ in range((ids.index(spell_id) - current) % len(ids)):
            self.book_key('Down')
        assert str(dialog.get_selected_scroll_id()) == spell_id

    def finish(self, error=None):
        if self.closed:
            return
        if self.finishing:
            if error and error != self.finish_error:
                self.note_error(error)
            return
        self.finishing = True
        self.finish_error = error
        self.end_deadline = time.monotonic() + 40
        self.end_not_before = time.monotonic() + .5
        self.report.update(status='ending_isolated_pie', error=error)
        try:
            self.save()
        except Exception:
            self.note_error('Save ending report: ' + traceback.format_exc())
        try:
            self.level.editor_request_end_play()
        except Exception:
            self.note_error('Request PIE shutdown: ' + traceback.format_exc())

    def tick(self, dt):
        if self.closed:
            return
        if not self.finishing:
            super().tick(dt)
            return
        if time.monotonic() < self.end_not_before:
            return
        try:
            if self.editor.get_game_world() or self.level.is_in_play_in_editor():
                if time.monotonic() < self.end_deadline:
                    self.level.editor_request_end_play()
                    return
                self.note_error('PIE shutdown timed out')
        except Exception:
            self.note_error('Wait for PIE shutdown: ' + traceback.format_exc())
        self.closed = True
        try:
            unreal.unregister_slate_post_tick_callback(self.handle)
        except Exception:
            self.note_error('Unregister callback: ' + traceback.format_exc())
        finally:
            self.restore_defaults()
        unchanged = False
        try:
            unchanged = self.hash_personal_saves() == self.personal_hashes
            if not unchanged:
                self.note_error('Personal save hash changed')
        except Exception:
            self.note_error('Read personal save hashes: ' + traceback.format_exc())
        self.report.update(status='failed' if self.finish_error else 'passed', error=self.finish_error,
                           personal_saves_unchanged=unchanged)
        try:
            self.save()
        except Exception:
            self.note_error('Save final report: ' + traceback.format_exc())
            self.report.update(status='failed', error=self.finish_error)
        unreal.log('SCROLL_PROGRESSION_PIE ' + json.dumps(self.report, ensure_ascii=False))

    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'fresh_journey', 150)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.book.is_ready() and self.book.get_editor_property('save_slot_name') == self.book_slot
        assert self.journey.get_completed_dungeon_runs() == self.book.get_completion_progress() == 0
        assert self.learned_count() == 5
        assert all(not s.is_passive() for s in self.book.get_learned_scrolls())
        self.case('Fresh profile starts with one active per element and no passive')
        yield from self.stand('Camp.WindwayStation')
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert self.slots() == ['ember-star', 'None', 'None']
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
        self.select_scroll('flowing-fire-fan')
        self.book_key('Enter')
        assert self.slots() == ['ember-star', 'None', 'None'] and self.learned_count() == 5
        yield from self.delay(.2)
        yield from self.screenshot('locked_fire_progression')
        self.select_scroll('ember-star')
        self.book_key('Three')
        self.book_key('Enter')
        assert self.slots() == ['None', 'None', 'ember-star']
        assert self.elements.set_element(unreal.AscendElement.WIND)
        self.select_scroll('returning-windblade')
        self.book_key('Two')
        self.book_key('Enter')
        assert self.slots() == ['None', 'returning-windblade', 'None']
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert self.slots() == ['None', 'None', 'ember-star']
        self.book_key('Escape')
        self.case('Real keyboard UI cannot equip locked spells; fire and wind keep independent active slots')

        yield from self.interact('CloudOverlook')
        yield from self.interact('WindwayWest')
        assert self.learned_count() == 5 and self.journey.get_completed_dungeon_runs() == 0
        self.case('Reading records and repairing the route do not grant completion-locked scrolls')

        # Enter through the actual journey interaction. Clear the natural boss encounter.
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
        assert self.flow.get_screen() == unreal.AscendBuildScreen.RESULT
        assert self.journey.get_completed_dungeon_runs() == 1
        assert self.book.get_completion_progress() == 1 and self.learned_count() == 20
        assert '第 1 次通关已保存' in str(self.flow.get_description())
        assert '卷轴已解锁 20 / 60' in str(self.flow.get_description())
        yield from self.screenshot('first_victory')
        yield from self.delay(.4)
        assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'victory_return', 150)
        assert self.journey.get_completed_dungeon_runs() == 1 and self.learned_count() == 20
        self.case('Natural boss-clear callback unlocks the first batch; result return does not count the victory twice')

        yield from self.stand('Camp.WindwayStation')
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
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
        assert self.slots() == ['None', 'returning-windblade', 'None']
        self.select_scroll('reed-breath')
        self.book_key('Two')
        self.book_key('Enter')
        self.wind_slots, self.wind_passives = self.slots(), self.slots(True)
        assert self.wind_passives == ['None', 'reed-breath', 'None']
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert (self.slots(), self.slots(True)) == (self.fire_slots, self.fire_passives)
        assert abs(self.magic.get_passive_bonuses().get_editor_property('spell_power_percent') - 2.0) < .001
        yield from self.delay(.2)
        yield from self.screenshot('fire_loadout_restored')
        self.book_key('Escape')
        yield from self.wait(lambda: self.journey.get_element() == unreal.AscendElement.FIRE, 'fire_selection_saved', 5)
        self.case('First-clear active and passive equip through UI; switching restores both groups and only the current passive')

        # New game instance: actual disk continuation, not the existing subsystem's memory.
        self.level.editor_request_end_play()
        yield from self.wait(lambda: self.editor.get_game_world() is None, 'end_first_pie')
        yield from self.delay(.5)
        self.level.editor_request_begin_play()
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'disk_continue', 150)
        assert self.journey.get_editor_property('save_slot_name') == self.slot
        assert self.book.get_editor_property('save_slot_name') == self.book_slot
        assert self.journey.get_completed_dungeon_runs() == 1 and self.learned_count() == 20
        assert self.elements.get_element() == unreal.AscendElement.FIRE
        assert (self.slots(), self.slots(True)) == (self.fire_slots, self.fire_passives)
        assert self.elements.set_element(unreal.AscendElement.WIND)
        assert (self.slots(), self.slots(True)) == (self.wind_slots, self.wind_passives)
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert (self.slots(), self.slots(True)) == (self.fire_slots, self.fire_passives)
        self.case('New PIE instance restores completion unlocks, selected element and both fire/wind six-slot configurations from disk')
        self.magic.toggle_spellbook()
        yield from self.delay(.4)
        yield from self.screenshot('disk_continue_fire')
        self.magic.close_spellbook()


_previous = getattr(unreal, '_scroll_progression_check', None)
assert _previous is None or _previous.closed
unreal._scroll_progression_check = ScrollProgressionCheck()
