"""Exercise the actual city/Sky City portals; writes Saved/ElementTravelPIE.json.

Run with the editor on DevelopmentMap and outside PIE. All changes are PIE-only.
"""
import json
import time
import traceback
from pathlib import Path
import unreal


class ElementTravelCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'End PIE before running this check'
        editor_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        assert unreal.GameplayStatics.get_current_level_name(editor_world, True) == 'DevelopmentMap'
        self.path = Path(unreal.Paths.project_saved_dir(), 'ElementTravelPIE.json')
        self.report = {'status': 'running', 'started_at': time.strftime('%Y-%m-%d %H:%M:%S'), 'stages': []}
        self.phase = 'initial'
        self.deadline = time.monotonic() + 900
        self.next_tick = 0
        self.session = None
        self.learned = {'WIND': 35., 'THUNDER': 13., 'WATER': 44., 'FIRE': 76., 'EARTH': 0.}
        self.settings = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
        self.previous_throttle = self.settings.get_editor_property('bThrottleCPUWhenNotForeground')
        self.settings.set_editor_property('bThrottleCPUWhenNotForeground', False)
        self.save()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def save(self):
        self.report['phase'] = self.phase
        self.path.write_text(json.dumps(self.report, indent=2), encoding='utf8')

    def finish(self, error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.session = None
        self.report.update(status='failed' if error else 'passed', error=error)
        self.save()
        self.level.editor_request_end_play()
        self.settings.set_editor_property('bThrottleCPUWhenNotForeground', self.previous_throttle)
        print('ELEMENT_TRAVEL_PIE', self.report['status'], error)

    def snapshot(self, world, pawn, label):
        elements = pawn.get_component_by_class(unreal.AscendElementComponent)
        canvas = pawn.get_component_by_class(unreal.FluidNinjaCppComponent)
        def path(obj):
            return obj.get_path_name() if obj else None
        material = canvas.get_editor_property('MI_Output') if canvas else None
        data = {
            'stage': label,
            'map': unreal.GameplayStatics.get_current_level_name(world, True),
            'pawn': pawn.get_path_name(),
            'element': str(elements.get_element()),
            'affinities': {name: elements.get_affinity(getattr(unreal.AscendElement, name)) for name in self.learned},
            'attack_multiplier': elements.get_attack_multiplier(),
            'attack_speed': pawn.get_combat_attack_speed(),
            'attack_speed_bonus': elements.get_attack_speed_bonus(),
            'max_energy_bonus': elements.get_max_energy_bonus(),
            'canvas_preset': path(canvas.get_editor_property('LoadedPresetAsset')) if canvas else None,
            'canvas_material': path(material.get_editor_property('Parent')) if material else None,
            'canvas_ready': bool(canvas and canvas.get_editor_property('InitDone')),
        }
        self.report['stages'].append(data)
        self.save()
        return data

    def check_restored(self, world, pawn, label, expected):
        assert unreal.GameplayStatics.get_game_instance(world) == self.session, 'OpenLevel replaced the session'
        actual = self.snapshot(world, pawn, label)
        for key in ('element', 'affinities', 'attack_multiplier', 'attack_speed', 'attack_speed_bonus', 'max_energy_bonus', 'canvas_preset', 'canvas_material'):
            a, b = actual[key], expected[key]
            assert abs(a - b) < .001 if isinstance(a, float) else a == b, (label, key, a, b)
        assert actual['canvas_ready'], (label, 'Ninja did not initialize')
        assert actual['pawn'] != expected['pawn'], 'Travel did not create a new pawn'
        # Check authored enemies where present; do not create editor fixtures in the game world.
        enemies = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnemyCharacter)
        for enemy in enemies:
            enemy_elements = enemy.get_component_by_class(unreal.AscendElementComponent)
            assert enemy_elements.get_element() == enemy_elements.initial_element, 'Player snapshot leaked into enemy'
            assert not enemy_elements.save_for_level_travel(), 'Enemy overwrote player snapshot'
        actual['authored_enemies_checked'] = len(enemies)
        self.save()

    def move_to(self, pawn, actor, offset):
        pawn.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
        pawn.set_actor_location(actor.get_actor_location() + offset, False, True)

    def enter(self, world, pawn):
        portals = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendSkyCityPortal)
        portal = next(p for p in portals if 'L_SkyCity' in str(p.destination_map))
        self.move_to(pawn, portal, unreal.Vector(0, -80, 100))
        assert portal.can_interact(), 'City portal is not usable'
        portal.interact()  # This is the normal OpenLevel path; never call SaveForLevelTravel from the test.

    def leave(self, world, pawn):
        portals = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendSkyCityPortal)
        portal = next(p for p in portals if isinstance(p.get_owner(), unreal.AscendSkyCityDungeon) and p.source_room_id == p.get_owner().current_room_id)
        self.move_to(pawn, portal, unreal.Vector(0, -80, 100))
        assert portal.can_interact(), 'Sky City return portal is not usable'
        portal.interact()

    def tick(self, dt):
        try:
            now = time.monotonic()
            assert now < self.deadline, ('Timed out', self.phase)
            if now < self.next_tick:
                return
            self.next_tick = now + .2
            if self.phase == 'restart':
                if self.level.is_in_play_in_editor():
                    return
                self.phase = 'fresh'
                self.level.editor_request_begin_play()
                return
            worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
            if not worlds:
                return
            world = worlds[0]
            if unreal.GameplayStatics.get_time_seconds(world) < 3.:
                return
            pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
            if not isinstance(pawn, unreal.AscendPlayerCharacter):
                return
            name = unreal.GameplayStatics.get_current_level_name(world, True)
            elements = pawn.get_component_by_class(unreal.AscendElementComponent)
            if self.phase == 'initial' and name == 'DevelopmentMap':
                self.session = unreal.GameplayStatics.get_game_instance(world)
                initial = self.snapshot(world, pawn, 'Fresh DevelopmentMap')
                assert elements.get_element() == unreal.AscendElement.NONE
                assert all(v == 0. for v in initial['affinities'].values())
                crystals = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendElementCrystal)
                crystal = next(c for c in crystals if c.element == unreal.AscendElement.FIRE)
                self.move_to(pawn, crystal, unreal.Vector(120, 0, 95))
                assert crystal.try_interact(pawn), 'Real Fire crystal interaction failed'
                for element, value in self.learned.items():
                    assert elements.set_affinity(getattr(unreal.AscendElement, element), value)
                self.expected = self.snapshot(world, pawn, 'Fire selected at crystal')
                self.phase = 'sky_fire'
                self.enter(world, pawn)
            elif self.phase == 'sky_fire' and name == 'L_SkyCity':
                self.check_restored(world, pawn, 'Sky City Fire restored', self.expected)
                assert elements.set_element(unreal.AscendElement.WIND)
                self.expected = self.snapshot(world, pawn, 'Wind selected in Sky City')
                self.phase = 'city_wind'
                self.leave(world, pawn)
            elif self.phase == 'city_wind' and name == 'DevelopmentMap':
                self.check_restored(world, pawn, 'City Wind restored', self.expected)
                assert elements.set_element(unreal.AscendElement.WATER)
                self.expected = self.snapshot(world, pawn, 'Water selected in city')
                self.phase = 'sky_water'
                self.enter(world, pawn)
            elif self.phase == 'sky_water' and name == 'L_SkyCity':
                self.check_restored(world, pawn, 'Sky City Water restored', self.expected)
                assert elements.set_element(unreal.AscendElement.NONE)
                self.expected = self.snapshot(world, pawn, 'Selection cleared in Sky City')
                self.phase = 'city_none'
                self.leave(world, pawn)
            elif self.phase == 'city_none' and name == 'DevelopmentMap':
                self.check_restored(world, pawn, 'City None restored', self.expected)
                self.session = None
                self.phase = 'restart'
                self.level.editor_request_end_play()
            elif self.phase == 'fresh' and name == 'DevelopmentMap':
                result = self.snapshot(world, pawn, 'New PIE session is neutral')
                assert elements.get_element() == unreal.AscendElement.NONE
                assert all(v == 0. for v in result['affinities'].values()), 'Old session leaked into new game'
                self.finish()
        except Exception:
            self.finish(traceback.format_exc())


unreal._element_travel_check = ElementTravelCheck()
