"""Verify water, fire and ground emitters in DevelopmentMap."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class NativeCheck(scope['CharacterCheck']):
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
        self.report['fixture']='Native elemental Archer projectile checks'
        for element,name,count in [(u.AscendElement.WATER,'ShatteredRain',5),(u.AscendElement.FIRE,'EmberVortex',0),(u.AscendElement.FIRE,'FlowingFireFan',5),(u.AscendElement.FIRE,'CinderGround',0)]:
            assert self.elements.set_element(element)
            yield from self.delay(.5)
            canvas=self.hero.get_component_by_class(u.FluidNinjaCppComponent)
            mode=str(canvas.get_editor_property('SimulationMode'))
            assert 'SMOKE' in mode.upper(),mode
            prefix='DA_ArcherPassive_' if name=='EmberVortex' else 'DA_Scroll_'
            spell=u.load_asset('/Game/Combat/Magic/'+prefix+name)
            ident=spell.get_editor_property('spell_id')
            for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
            record(spell,'required_level')
            spell.set_editor_property('required_level',1)
            if not book.get_scroll_rank(ident):
                assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,element)
            assert book.get_scroll_rank(ident)==1,str(book.get_last_reward_message())
            assert magic.equip_scroll(1,ident),str(magic.get_last_cast_failure())
            assert L.set_player_elemental_energy(100)
            assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
            def current():
                return u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendMagicProjectile if count else u.AscendMagicField)
            if name=='EmberVortex':
                yield from self.wait(lambda:any(a.get_components_by_class(u.NiagaraComponent) for a in current()),'vortex',8)
            actors=current()
            assert len(actors)==(count or 1),(name,len(actors))
            yield from self.delay(.25 if count else 1.)
            path=Path(u.Paths.project_saved_dir(),name+'.png').resolve()
            self.report['screenshots'][name]=path.as_posix()
            u.SystemLibrary.execute_console_command(self.world,f'HighResShot 1 filename="{path.as_posix()}"',self.pc)
            writers=0
            for a in actors:
                for comp in a.get_components_by_class(u.NiagaraComponent):
                    value=comp.get_variable_float('NinjaCanvasEnabled')
                    if (value[0] if isinstance(value,tuple) else value)>.5: writers+=1
            self.case(name,count=len(actors),writers=writers,mode=mode)
            assert writers>=(count or 1),(name,writers)
            if name=='EmberVortex':
                yield from self.wait(lambda:not current(),'vortex_retire',10)
            yield from self.delay(1.5)
u._nativecheck=NativeCheck('NativeArcherPIE.json')
