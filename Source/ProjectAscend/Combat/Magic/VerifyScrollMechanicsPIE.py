"""Isolated real-drop/pickup and cast integration for the ten new active scrolls.
Synthetic kill rewards select the test content; actual damage/pickup/save/cast code is used.
The native Mechanics tests assert damage, healing, cover, timing and control recovery.
"""
from pathlib import Path
import runpy
import unreal
assert "-nullrhi" not in unreal.SystemLibrary.get_command_line().lower(), "PIE verification requires the graphical editor, not the automation process"
source = Path(unreal.Paths.project_dir(), 'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py')
scope = {'__name__': 'scroll_mechanics_fixture'}
exec(compile(source.read_text(encoding='utf-8').partition('\n_previous =')[0], str(source), 'exec'), scope)
data = runpy.run_path(str(source.with_name('ScrollCatalogData.py')))

class MechanicsCheck(scope['ScrollProgressionCheck']):
    def __init__(self):
        super().__init__('ScrollMechanicsPIE.json')
        self.report['fixture'] = 'Isolated save; deterministic reward weights; actual GAS kills, ground pickups, element equipment and casts'
    def place(self, point, yaw=0):
        if not getattr(self,'on_platform',False):
            return super().place(point,yaw)
        self.combat.cancel_attack()
        self.movement.stop_movement_immediately()
        self.hero.set_actor_location(point,False,True)
        self.hero.set_actor_rotation(unreal.Rotator(0,yaw,0),True)
        self.pc.set_control_rotation(unreal.Rotator(0,yaw,0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'fresh_profile', 150)
        assert self.learned_count() == 5
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        yield from self.stand('Camp.WindwayStation')
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        yield from self.delay(.5)
        self.on_platform = True
        origin = self.hero.get_actor_location()
        catalog = self.book.get_catalog()
        profile = catalog.get_editor_property('progression_profile')
        for name, value in [('normal_experience',5000), ('normal_drop_chance',1.)]:
            self.restore_settings += ((profile,name,profile.get_editor_property(name)),)
            profile.set_editor_property(name,value)
        all_scrolls = list(catalog.get_editor_property('scrolls'))
        for scroll in all_scrolls:
            self.restore_settings += ((scroll,'drop_weight',scroll.get_editor_property('drop_weight')),)
            scroll.set_editor_property('drop_weight',.000001)
        self.magic.set_editor_property('allow_configuration_anywhere', True)
        # Each selected reward has essentially all of the valid positive weight.
        # Keep all non-starter weights positive so the production catalog stays valid.
        for spec in data['MECHANICAL_ACTIVES']:
            sid = spec['spell_id']
            scroll = catalog.find_scroll(sid)
            scroll.set_editor_property('drop_weight',1000000.)
            self.place(origin)
            yield from self.delay(.15)
            enemy = unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
            assert unreal.AscendMagicUITestLibrary.apply_player_progression_damage(enemy,10000.)
            enemy.destroy_actor()
            drops = unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendDroppedScroll)
            item = next(x for x in drops if str(x.get_scroll().get_editor_property('spell_id')) == sid)
            assert not self.book.is_learned(sid)
            self.place(item.get_actor_location()+unreal.Vector(-140,0,90))
            yield from self.delay(.3)
            assert item.try_collect(self.hero)
            assert self.book.is_learned(sid)
            scroll.set_editor_property('drop_weight',.000001)
            self.case('New active requires its physical pickup: '+sid)
        assert self.learned_count() == 15
        for spec in data['MECHANICAL_ACTIVES']:
            self.place(origin)
            yield from self.delay(.2)
            assert self.elements.set_element(getattr(unreal.AscendElement,spec['element']))
            yield from self.delay(.25)
            assert self.magic.equip_scroll(1,spec['spell_id'])
            assert unreal.AscendMagicUITestLibrary.set_player_elemental_energy(100.)
            targets = []
            center = spec.get('pulse_forward_offset',0.) or (600. if spec['execution']=='PROJECTILE' else 200.)
            for dx,dy in [(0,0),(180,100),(340,-100)]:
                target = unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
                target.set_actor_location(origin+unreal.Vector(center+dx,dy,0),False,True)
                targets.append(target)
            before = unreal.AscendMagicUITestLibrary.get_player_elemental_energy()
            assert self.magic.request_cast_slot(1), str(self.magic.get_editor_property('last_cast_failure'))
            after = unreal.AscendMagicUITestLibrary.get_player_elemental_energy()
            assert abs(before-after-self.magic.get_effective_energy_cost(catalog.find_scroll(spec['spell_id']))) < .01
            assert not self.magic.request_cast_slot(1)
            self.case('New active casts and pays exactly once: '+spec['spell_id'])
            if spec['execution']=='PULSE':
                assert unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendMagicField)
                yield from self.delay(.15)
                yield from self.screenshot('scroll_'+spec['spell_id'])
            elif spec.get('chain_targets',0):
                yield from self.delay(.3)
                yield from self.screenshot('scroll_'+spec['spell_id'])
            yield from self.delay(spec.get('initial_delay',0)+(spec.get('pulse_count',1)-1)*spec.get('pulse_interval',.75)+.6)
            assert not unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendMagicField)
            for target in targets:
                if unreal.SystemLibrary.is_valid(target): target.destroy_actor()
        self.case('All persistent actors retire after their configured final pulse')
        # Restore asset values before ending PIE; no modified gameplay asset is saved.
        for obj,name,value in self.restore_settings[3:]: obj.set_editor_property(name,value)

previous = getattr(unreal,'_scroll_mechanics_check',None)
assert previous is None or previous.closed
unreal._scroll_mechanics_check = MechanicsCheck()
