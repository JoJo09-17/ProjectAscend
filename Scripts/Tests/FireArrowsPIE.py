"""Verify fire thread sweep, recall and timed seed propagation in DevelopmentMap."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class FireArrowsCheck(scope['CharacterCheck']):
    MAP='/Game/Maps/DevelopmentMap'

    def run(self):
        def ready():
            self.world = self.editor.get_game_world()
            if not self.world:
                return False
            self.pc = u.GameplayStatics.get_player_controller(self.world, 0)
            return self.pc and self.pc.get_controlled_pawn() and u.GameplayStatics.get_time_seconds(self.world) > 2

        yield from self.wait(ready, 'development_world', 150)
        level_name = u.GameplayStatics.get_current_level_name(self.world, True)
        assert level_name == 'DevelopmentMap', level_name
        self.report['map'] = self.world.get_path_name()
        original = self.pc.get_controlled_pawn()
        archer = u.load_class(None, '/Game/Blueprints/BP_AscendArcher.BP_AscendArcher_C')
        if original.get_class() != archer:
            transform = original.get_actor_transform()
            original.set_actor_enable_collision(False)
            original.set_actor_hidden_in_game(True)
            gameplay = u.get_default_object(u.GameplayStatics)
            scale = u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
            pawn = gameplay.call_method('BeginDeferredActorSpawnFromClass', args=(self.world, archer, transform, u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
            gameplay.call_method('FinishSpawningActor', args=(pawn, transform, scale))
            self.pc.possess(pawn)
        yield from self.delay(.7)
        self.hero = self.pc.get_controlled_pawn()
        assert self.hero.get_class() == archer
        self.elements = self.hero.get_component_by_class(u.AscendElementComponent)
        u.WidgetLibrary.set_input_mode_game_only(self.pc, False)
        assert self.elements.set_element(u.AscendElement.FIRE)

        magic=self.hero.get_component_by_class(u.AscendMagicScrollComponent)
        magic.set_editor_property('allow_configuration_anywhere',True)
        book=magic.get_spellbook()
        L=u.AscendMagicUITestLibrary
        u.WidgetLibrary.set_focus_to_game_viewport()
        yield from self.delay(.5)
        assert L.prepare_scroll_casting_platform()
        yield from self.delay(.5)
        cat=book.get_catalog()
        prog=cat.get_editor_property('progression_profile')
        def record(o,k):
            self.restore_settings+=((o,k,o.get_editor_property(k)),)
        record(prog,'normal_drop_chance')
        prog.set_editor_property('normal_drop_chance',1.)
        entries=cat.get_editor_property('scrolls')
        for s in entries:record(s,'drop_weight')
        def enemy():return L.spawn_progression_test_enemy(u.AscendProgressionRewardKind.NORMAL)
        def hp(actor):
            a=next(a for a in u.ObjectIterator(u.AscendAttributeSet) if a.get_outer()==actor)
            return float(a.get_editor_property('health').get_editor_property('current_value'))

        self.report['fixture']='Archer fire thread and kindling on isolated DevelopmentMap platform'
        def cast(ident):
            spell=cat.find_scroll(ident)
            for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
            assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,u.AscendElement.FIRE)
            assert book.get_scroll_rank(ident)==1,str(book.get_last_reward_message())
            assert magic.equip_scroll(1,ident),str(magic.get_last_cast_failure())
            assert L.set_player_elemental_energy(100)
            assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
            return self.hero.get_actor_forward_vector(),self.hero.get_actor_right_vector()
        def fields():return u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendFireArrowField)
        def place(x,y):
            e=enemy()
            assert e.set_actor_location(origin+f*x+r*y,False,True)
            return e
        def shot(name):
            path=Path(u.Paths.project_saved_dir(),name+'.png').resolve()
            self.report['screenshots'][name]=path.as_posix()
            u.SystemLibrary.execute_console_command(self.world,f'HighResShot 1 filename="{path.as_posix()}"',self.pc)
        origin=self.hero.get_actor_location()
        f,r=cast('archer-fire-thread')
        a,b,c=place(440,0),place(270,220),place(300,-350)
        assert not magic.request_cast_slot(1)
        yield from self.wait(lambda:hp(a)<100,'anchor',5)
        before=hp(a)
        assert hp(b)==hp(c)==100
        self.hero.set_actor_location(origin+r*320,False,True)
        yield from self.wait(lambda:hp(b)<100,'sweep',3)
        yield from self.delay(.3)
        assert hp(a)==before and hp(b)==before and hp(c)==100
        fx=fields()[0].get_components_by_class(u.NiagaraComponent)
        assert len(fx)>2
        for comp in fx:
            flag=comp.get_variable_float('NinjaCanvasEnabled')
            assert (flag[0] if isinstance(flag,tuple) else flag)>.5
        self.case('Sweep once per enemy',marked=before,writers=len(fx))
        shot('ArcherFireThread')
        yield from self.delay(.35)
        assert L.set_player_elemental_energy(0)
        assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
        assert hp(a)==hp(b)<before and hp(c)==100 and not magic.request_cast_slot(1)
        self.case('Free recall once during cooldown',detonated=hp(a),outside=hp(c))
        yield from self.wait(lambda:not fields(),'retire',4)
        for e in (a,b,c):e.destroy_actor()
        origin=self.hero.get_actor_location()
        f,r=cast('archer-kindling')
        targets=[place(380,0),place(380,320),place(380,640),place(380,-680)]
        def values():return [hp(e) for e in targets]
        yield from self.wait(lambda:hp(targets[0])<100,'implant',4)
        first=values()
        assert first[1:]==[100]*3
        yield from self.wait(lambda:hp(targets[1])<100,'spread1',5)
        second=values()
        assert second[0]<first[0] and second[2:]==[100]*2
        yield from self.wait(lambda:hp(targets[2])<100,'spread2',5)
        shot('ArcherKindling')
        self.case('Two delayed transfers with burn',first=first,second=second,third=values())
        yield from self.wait(lambda:not fields(),'seed_retire',6)
        last=values()
        assert last[3]==100
        yield from self.delay(.8)
        assert values()==last
        self.case('No late ticks or distant spread',health=last)
u._firearrows=FireArrowsCheck('FireArrowsPIE.json')
