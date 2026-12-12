"""Isolated real-GAS physical loot and actual gamepad A pickup acceptance."""
from pathlib import Path
import unreal

source = Path(unreal.Paths.project_dir(), 'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py')
scope = {'__name__': 'physical_scroll_fixture'}
exec(compile(source.read_text(encoding='utf-8').partition('\n_previous =')[0], str(source), 'exec'), scope)

class PhysicalScrollCheck(scope['ScrollProgressionCheck']):
    def __init__(self):
        super().__init__('PhysicalScrollPickupPIE.json')
        self.report['fixture'] = 'Real player GAS kill; transient enemy; player reposition; actual Slate gamepad A pickup; independent saves'

    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'fresh_profile', 150)
        assert self.learned_count() == 5
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        profile = self.book.get_catalog().get_editor_property('progression_profile')
        tuning = {n: profile.get_editor_property(n) for n in ('normal_experience','normal_drop_chance')}
        self.restore_settings += tuple((profile,n,v) for n,v in tuning.items())
        profile.set_editor_property('normal_experience',20)
        profile.set_editor_property('normal_drop_chance',1.)
        yield from self.stand('Camp.WindwayStation')
        self.place(self.hero.get_actor_location()+unreal.Vector(0,600,0))
        yield from self.delay(.3)
        enemy = unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
        assert unreal.AscendMagicUITestLibrary.apply_player_progression_damage(enemy,10000.)
        assert enemy.is_dead()
        enemy.destroy_actor()
        items = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendDroppedScroll)
        assert len(items)==1 and self.learned_count()==5 and self.book.get_total_experience()==20
        item = items[0]
        self.pickup_id = item.get_scroll().get_editor_property('spell_id')
        assert not self.book.is_learned(self.pickup_id)
        assert not self.magic.equip_scroll(2,self.pickup_id)
        self.case('Real kill grants XP and spawns a physical scroll without learning it')
        yield from self.key('Gamepad_FaceButton_Bottom')
        yield from self.delay(.3)
        assert not self.book.is_learned(self.pickup_id)
        self.case('Pressing A outside pickup radius cannot acquire the scroll')
        self.place(item.get_actor_location()+unreal.Vector(-170,0,0))
        yield from self.delay(.5)
        yield from self.screenshot('physical_scroll_nearby_prompt')
        yield from self.key('Gamepad_FaceButton_Bottom')
        yield from self.delay(.3)
        assert self.book.is_learned(self.pickup_id) and self.learned_count()==6
        assert not unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendDroppedScroll)
        self.case('Actual gamepad A interaction acquires and removes the physical scroll')
        yield from self.screenshot('physical_scroll_collected')
        for n,v in tuning.items(): profile.set_editor_property(n,v)
        self.level.editor_request_end_play()
        yield from self.wait(lambda: self.editor.get_game_world() is None,'end_pie')
        yield from self.delay(.5)
        self.level.editor_request_begin_play()
        yield from self.wait(lambda: self.ready('L_Tianqiong'),'reload',150)
        assert self.book.is_learned(self.pickup_id) and self.book.get_total_experience()==20
        assert self.learned_count()==6
        self.case('New game instance restores only the actually collected scroll and XP from disk')

previous = getattr(unreal,'_physical_scroll_check',None)
assert previous is None or previous.closed
unreal._physical_scroll_check = PhysicalScrollCheck()
