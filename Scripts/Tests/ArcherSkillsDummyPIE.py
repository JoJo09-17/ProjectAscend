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
        def move(actor,point):
            assert actor.set_actor_location(point+u.Vector(0,0,16),False,True)
        attrs=[next(v for v in u.ObjectIterator(u.AscendAttributeSet) if v.get_outer()==d) for d in (a,b,c,far)]
        def health():return [v.get_editor_property('health').get_editor_property('current_value') for v in attrs]
        self.report['order']=[x.get_name() for x in [a,b,c,far]]
        cases=[
            ('flowing-fire-fan',720,275,2.0),
            ('archer-blast-step',205,160,2.65),
            ('archer-ember-vortex',600,187,5.45),
            ('cinder-ground',650,253,7.35),
            ('shattered-rain',780,164,2.1),
            ('archer-wave-skip',490,310,3.5),
            ('archer-rain-arrow',650,200,4.25),
            ('archer-water-curtain',505,202,3.65),
            ('archer-water-mirage',810,185,5.55)]
        for ident,dist,side,duration in cases:
            if ONLY and ident not in ONLY:continue
            spell=cat.find_scroll(ident)
            element=spell.get_editor_property('element')
            yield from self.delay(.9)
            assert self.elements.set_element(element)
            yield from self.delay(.5)
            if element==u.AscendElement.WATER:
                canvas=self.hero.get_component_by_class(u.FluidNinjaCppComponent)
                assert canvas.get_editor_property('UsePressureSolver1__DefaultIs2_')
                assert canvas.get_editor_property('PressureSolver1_MaxIterations')==10
                assert not canvas.get_editor_property('LOD1_ReduceSimQuality')
                self.report['water_solver']='Native Jacobi, 18 passes'
            record(spell,'required_level')
            spell.set_editor_property('required_level',1)
            for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
            rank=spell.get_editor_property('max_rank')
            while book.get_scroll_rank(ident)<rank:
                old=book.get_scroll_rank(ident)
                assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,element)
                assert book.get_scroll_rank(ident)>old,str(book.get_last_reward_message())
            assert magic.equip_scroll(1,ident),str(magic.get_last_cast_failure())
            assert L.set_player_elemental_energy(100)
            origin=u.Vector(1200,1645,226)
            start=origin-f*dist
            move(self.hero,start)
            move(a,origin)
            move(b,origin+r*side)
            move(c,origin-r*side+(f*175 if ident=='archer-wave-skip' else u.Vector()))
            move(far,origin-f*1250-r*650)
            yield from self.delay(.95)
            def aim():
                v=self.pc.project_world_location_to_screen(a.get_actor_location(),True)
                self.pc.set_mouse_location(round(v.x),round(v.y))
            aim()
            yield from self.delay(.22)
            before=health()
            initial=a.get_actor_location()
            movement=a.get_component_by_class(u.CharacterMovementComponent)
            starts=[o.get_actor_location() for o in (a,b,c)]
            speed=movement.get_max_speed()
            slow=speed
            peak=shift=0.
            fast=ident in ('shattered-rain','archer-wave-skip')
            G.set_global_time_dilation(self.world,.078 if fast else (.19 if duration<4 else .26))
            clock=lambda:G.get_time_seconds(self.world)
            t0=clock()
            frames=[]
            cast=again=False
            enemy=missile=None
            focused=False
            lib=u.get_default_object(u.GameplayStatics)
            def spawn(cls,point,owner):
                tr=u.Transform(location=point,rotation=(f*-1.).rotator())
                scale=u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
                obj=lib.call_method('BeginDeferredActorSpawnFromClass',args=(self.world,cls,tr,u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,owner,scale))
                lib.call_method('FinishSpawningActor',args=(obj,tr,scale))
                return obj
            while clock()-t0 < duration:
                t=clock()-t0
                if not cast and t>=.4:
                    aim()
                    assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
                    cast=True
                if ident=='archer-blast-step' and not again and t>.63:
                    again=magic.request_cast_slot(1)
                if ident=='archer-water-curtain':
                    if missile is None and t>1.33:
                        field=G.get_all_actors_of_class(self.world,u.AscendWaterArrowField)[0]
                        pos=field.get_actor_location()+field.get_actor_forward_vector()*68+field.get_actor_right_vector()*104+u.Vector(0,0,105)
                        f=field.get_actor_forward_vector()
                        missile=spawn(u.AscendRangedProjectile,pos,a)
                        missile.initialize_projectile(field.get_actor_forward_vector()*-1.,6.,460.,12.,False)
                    if t>1.95 and not again:
                        again=magic.request_cast_slot(1)
                if ident=='archer-water-mirage' and t>1.05:
                    mirrors=G.get_all_actors_of_class(self.world,u.AscendWaterMirage)
                    if mirrors and enemy is None:
                        point=mirrors[0].get_actor_location()-r*135
                        enemy=spawn(u.load_class(None,'/Game/Blueprints/AI/BP_Slime.BP_Slime_C'),point,None)
                    if mirrors and enemy and enemy.get_controller():
                        focused |= enemy.get_controller().get_focus_actor()==mirrors[0]
                slow=min(slow,movement.get_max_speed())
                peak=max(peak,a.get_actor_location().z-initial.z)
                shift=max(shift,*[(o.get_actor_location()-v).dot(f) for o,v in zip((a,b,c),starts)])
                if not frames or t-frames[-1][0]>=(.015 if fast else .032):
                    frame=root/(ident+'_'+str(len(frames)).zfill(4)+'_')
                    cmd(f'Shot showui filename="{frame.as_posix()}.png"')
                    frames.append((t,health()))
                yield
            G.set_global_time_dilation(self.world,1.)
            (root/f'{ident}.json').write_text(json.dumps(frames))
            self.case(ident,before=before,after=health(),frames=len(frames),rank=rank,slow=slow,speed=speed,peak=peak,shift=shift,again=again,focused=focused)
            self.save()
            yield from self.delay(1.2)
        for row in self.report['cases']:
            key=row['name']
            if key=='archer-water-mirage':assert row['slow']<row['speed'] and row['focused'],row
            elif key=='archer-water-curtain':assert row['again'] and row['shift']>20,row
            else:assert row['before'][0]>row['after'][0],row
ONLY=globals().get('capture_skills',[])
u._dummy_capture=DummyCapture('ArcherSkillsDummyPIE.json')
