"""Capture Archer skills against real BP_Dummy actors in DevelopmentMap."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class DummyCapture(scope['CharacterCheck']):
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

        yield from self.delay(.5)
        cat=book.get_catalog()
        prog=cat.get_editor_property('progression_profile')
        def record(o,k):
            self.restore_settings+=((o,k,o.get_editor_property(k)),)
        record(prog,'normal_drop_chance')
        prog.set_editor_property('normal_drop_chance',1.)
        entries=cat.get_editor_property('scrolls')
        for s in entries:record(s,'drop_weight')
        import json
        root=Path(u.Paths.project_saved_dir(),'DummyPIE',self.report['run_id']).resolve()
        root.mkdir(parents=True,exist_ok=True)
        self.report.update(fixture='DevelopmentMap BP_Dummy',frames=str(root))
        G=u.GameplayStatics
        targets=list(G.get_all_actors_of_class(self.world,u.AscendDummyEnemy))
        self.report['placed']=[(d.get_name(),str(d.get_actor_location())) for d in targets]
        self.report['spawn']=str(self.hero.get_actor_location())
        self.save()
        def cmd(value):u.SystemLibrary.execute_console_command(self.world,value,self.pc)
        assert len(targets)>=4
        targets.sort(key=lambda d:(d.get_actor_location()-u.Vector(1200,1645,226)).length())
        a,b,c,far=targets[:4]
        origin=a.get_actor_location()
        f=u.Vector(.8,.6,0)
        r=u.Vector(-.6,.8,0)
        start=origin-f*540
        def move(actor,point):
            assert actor.set_actor_location(point+u.Vector(0,0,20),False,True)
        move(self.hero,start)
        move(b,origin-f*268+r*228)
        move(c,origin+f*256-r*242)
        attrs=[next(v for v in u.ObjectIterator(u.AscendAttributeSet) if v.get_outer()==d) for d in (a,b,c,far)]
        def health():return [v.get_editor_property('health').get_editor_property('current_value') for v in attrs]
        self.report['order']=[x.get_name() for x in [a,b,c,far]]
        yield from self.delay(1.)
        for slot,ident in enumerate(['archer-fire-thread','archer-kindling'],1):
            spell=cat.find_scroll(ident)
            for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
            assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,u.AscendElement.FIRE)
            assert magic.equip_scroll(slot,ident),str(magic.get_last_cast_failure())
            assert L.set_player_elemental_energy(100)
            move(self.hero,start)
            yield from self.delay(.8)
            def aim():
                v=self.pc.project_world_location_to_screen(a.get_actor_location(),True)
                self.pc.set_mouse_location(round(v.x),round(v.y))
            aim()
            yield from self.delay(.2)
            before=health()
            G.set_global_time_dilation(self.world,.17)
            clock=lambda:G.get_time_seconds(self.world)
            t0=clock()
            frames=[]
            cast=recall=False
            while clock()-t0 < (3.65 if slot==1 else 4.95):
                t=clock()-t0
                if not cast and t>=.42:
                    aim()
                    assert magic.request_cast_slot(slot),str(magic.get_last_cast_failure())
                    cast=True
                    self.report[ident]=str(self.hero.get_actor_forward_vector())
                if slot==1 and 1.12<t<1.88:
                    self.hero.add_movement_input(r,1.,True)
                if slot==1 and t>2.47 and not recall:
                    assert magic.request_cast_slot(slot),str(magic.get_last_cast_failure())
                    recall=True
                if not frames or t-frames[-1][0]>=.035:
                    frame=root/(str(slot)+'_'+str(len(frames)).zfill(4)+'_')
                    cmd(f'Shot showui filename="{frame.as_posix()}.png"')
                    frames.append((t,health()))
                yield
            G.set_global_time_dilation(self.world,1.)
            (root/f'{slot}.json').write_text(json.dumps(frames))
            self.case(ident,before=before,after=health(),frames=len(frames))
            self.save()
            yield from self.delay(.6)
        line,seed=self.report['cases']
        assert [old-new for old,new in zip(line['before'],line['after'])]==[39,39,0,0]
        assert seed['before'][3]==seed['after'][3]
        assert all(old>new for old,new in zip(seed['before'][:3],seed['after'][:3]))
        assert all(x['before'][0]>x['after'][0] for x in self.report['cases'])
u._dummy_capture=DummyCapture("ArcherDummyPIE.json")
