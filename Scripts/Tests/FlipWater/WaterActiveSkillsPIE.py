"""Exercise all five rain and curtain ranks through the equipped water Archer spell slots."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class WaterCheck(scope['CharacterCheck']):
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
        assert self.elements.set_element(u.AscendElement.WATER)

        magic=self.hero.get_component_by_class(u.AscendMagicScrollComponent)
        magic.set_editor_property('allow_configuration_anywhere',True)
        book=magic.get_spellbook()
        self.report['fixture']='DevelopmentMap Archer water active skills, real spell slots and enemy projectiles'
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
        def fields():return u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendWaterArrowField)
        def now():return u.GameplayStatics.get_time_seconds(self.world)
        def enemy():return L.spawn_progression_test_enemy(u.AscendProgressionRewardKind.NORMAL)
        def hp(actor):
            a=next(a for a in u.ObjectIterator(u.AscendAttributeSet) if a.get_outer()==actor)
            return float(a.get_editor_property('health').get_editor_property('current_value'))
        for rain,ident,count in [(True,'archer-rain-arrow',3),(False,'archer-water-curtain',2)]:
            spell=cat.find_scroll(ident)
            for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
            for rank in range(1,count+1):
                assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,u.AscendElement.WATER)
                assert book.get_scroll_rank(ident)==rank
                assert magic.equip_scroll(1,ident)
                assert L.set_player_elemental_energy(100)
                assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
                yield from self.wait(lambda:bool(fields()),'arrow_lands',3)
                f=fields()[0]
                ground=f.get_actor_location()
                d=f.get_actor_forward_vector()
                e=enemy()
                e.get_component_by_class(u.CharacterMovementComponent).set_editor_property('run_physics_with_no_controller',True)
                e.set_actor_location(ground+u.Vector(0,0,92)+d*(40 if rain else 180),False,True)
                if rain:
                    move=e.get_component_by_class(u.CharacterMovementComponent)
                    base=move.get_max_speed()
                    health=hp(e)
                    yield from self.delay(.9)
                    speed=move.get_max_speed()
                    assert hp(e)<health and abs(speed/base-(1 if rank==1 else .6))<.02,(hp(e),speed,base)
                    yield from self.wait(lambda:not fields(),'rain_finish',5)
                    yield from self.delay(.4)
                    damage=health-hp(e)
                    if rank==1:regular=damage
                    if rank==3:assert damage>regular,(damage,regular)
                    assert abs(move.get_max_speed()-base)<1
                    self.case('Rain '+str(rank),damage=damage,move_speed=speed)
                else:
                    assert not magic.request_cast_slot(1)
                    # Fire across the curtain from an off-axis position so the hero cannot consume the arrow.
                    origin=ground+d*90+f.get_actor_right_vector()*110+u.Vector(0,0,105)
                    incoming=u.Vector(-d.x,-d.y,-d.z)
                    tr=u.Transform(location=origin,rotation=incoming.rotator())
                    lib=u.get_default_object(u.GameplayStatics)
                    scale=u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
                    def shoot(owner):
                        arrow=lib.call_method('BeginDeferredActorSpawnFromClass',args=(self.world,u.AscendRangedProjectile,tr,u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,owner,scale))
                        lib.call_method('FinishSpawningActor',args=(arrow,tr,scale))
                        arrow.initialize_projectile(incoming,6.,1100.,12.,False)
                        return arrow
                    friendly=shoot(self.hero)
                    yield from self.delay(.25)
                    assert u.SystemLibrary.is_valid(friendly)
                    assert (friendly.get_actor_location()-ground).dot(d)<-20
                    friendly.destroy_actor()
                    assert not magic.request_cast_slot(1)
                    arrow=shoot(e)
                    yield from self.delay(.45)
                    assert not u.SystemLibrary.is_valid(arrow), (str(arrow.get_actor_location()-origin),str(d),str(arrow.get_velocity()))
                    if rank==2:assert L.set_player_elemental_energy(0)
                    before=L.get_player_elemental_energy()
                    start=e.get_actor_location()
                    assert magic.request_cast_slot(1)==(rank==2),str(magic.get_last_cast_failure())
                    assert abs(before-L.get_player_elemental_energy())<.1
                    if rank==2:
                        yield from self.wait(lambda: (e.get_actor_location()-start).dot(d)>20,'wave_knockback',1.5)
                        assert not magic.request_cast_slot(1)
                    self.case('Curtain '+str(rank),intercepted=True,free_recast=rank==2)
                e.destroy_actor()
                yield from self.wait(lambda:book.get_cooldown_remaining(ident)<=0,'cooldown',10)
u._water_skills=WaterCheck('WaterActiveSkillsPIE.json')


