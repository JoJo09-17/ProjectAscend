"""Verify Blast Step ranks, airborne recast and one-shot full draw in DevelopmentMap."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class BlastStepCheck(scope['CharacterCheck']):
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

        self.report['fixture']='DevelopmentMap Archer Blast Step, isolated spellbook and live GAS targets'
        ident='archer-blast-step'
        spell=cat.find_scroll(ident)
        for s in entries:s.set_editor_property('drop_weight',10000000. if s==spell else .000001)
        def shots():return u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendMagicProjectile)
        move=self.hero.get_component_by_class(u.CharacterMovementComponent)
        impact=spell.get_editor_property('BlastImpactFX')
        trail=spell.get_editor_property('RetreatTrailFX')
        fire=spell.get_editor_property('ProjectileProfile').get_editor_property('WorldTrailByElement')[u.AscendElement.FIRE]
        def active(asset):
            return [c for c in u.ObjectIterator(u.NiagaraComponent) if c.get_asset()==asset and c.get_world()==self.world and c.is_active()]
        def bound(asset,count):
            components=active(asset)
            assert len(components)==count,(asset,len(components))
            for c in components:
                flag=c.get_variable_float('NinjaCanvasEnabled')
                assert (flag[0] if isinstance(flag,tuple) else flag)>.5,asset
        for rank in range(1,4):
            assert book.queue_combat_reward(u.GuidLibrary.new_guid(),u.AscendProgressionRewardKind.NORMAL,u.AscendElement.FIRE)
            assert book.get_scroll_rank(ident)==rank,str(book.get_last_reward_message())
            assert magic.equip_scroll(1,ident)
            assert L.set_player_elemental_energy(100)
            start=self.hero.get_actor_location()
            assert magic.request_cast_slot(1),str(magic.get_last_cast_failure())
            direction=self.hero.get_actor_forward_vector()
            assert not magic.request_cast_slot(1)
            e=enemy()
            e.get_component_by_class(u.CharacterMovementComponent).set_editor_property('run_physics_with_no_controller',True)
            origin=start+direction*210
            e.set_actor_location(origin,False,True)
            yield from self.wait(lambda:move.is_falling(),'launch',3)
            assert not magic.has_blast_charge()
            assert L.set_player_elemental_energy(0)
            assert magic.request_cast_slot(1)==(rank>=2),str(magic.get_last_cast_failure())
            arrows=len(shots())
            bound(trail,1)
            bound(impact,1)
            if arrows:bound(fire,2)
            assert arrows==(2 if rank>1 else 0),arrows
            assert L.get_player_elemental_energy()==0
            assert not magic.request_cast_slot(1)
            for _ in range(2 if rank==1 else 5):yield
            path=Path(u.Paths.project_saved_dir(),'Screenshots',f'BlastStep_{self.run_id}_{rank}.png').resolve()
            u.SystemLibrary.execute_console_command(self.world, f'HighResShot 1 filename="{path.as_posix()}"', self.pc)
            self.report['screenshots'][str(rank)]=str(path)
            if rank==1:
                canvas=self.hero.get_component_by_class(u.FluidNinjaCppComponent)
                rt=canvas.get_editor_property('InputRenderTarget')
                pixels=u.RenderingLibrary.read_render_target_raw_pixel_area(self.hero,rt,0,0,rt.size_x,rt.size_y,normalize=False)
                density=max(v.b for v in pixels)
                velocity=max(abs(v.r)+abs(v.g) for v in pixels)
                self.case('Niagara canvas input',density=density,velocity=velocity)
                assert density>0 and velocity>0
            yield from self.wait(lambda:move.is_moving_on_ground(),'land',3)
            assert not active(trail)
            retreat=(start-self.hero.get_actor_location()).dot(direction)
            push=(e.get_actor_location()-origin).dot(direction)
            self.case('Blast step rank '+str(rank),retreat=retreat,push=push,damage=100-hp(e),arrows=arrows,charge=magic.has_blast_charge())
            assert retreat>50 and push>10 and hp(e)<100,(retreat,push,hp(e))
            assert magic.has_blast_charge()==(rank==3)
            e.destroy_actor()
            if rank<3:yield from self.wait(lambda:book.get_cooldown_remaining(ident)<=0,'cooldown',14)
            if rank==1:
                # Isolated playback, no projectile, retreat trail or target impact.
                assert not shots() and not active(trail) and not active(impact) and not active(fire)
                binding=self.hero.get_component_by_class(u.AscendNinjaCanvasBindingComponent)
                loc=self.hero.get_actor_location()+direction*220-u.Vector(0,0,75)
                ring=u.NiagaraFunctionLibrary.spawn_system_at_location(self.hero,impact,loc,auto_activate=False)
                assert binding.bind_niagara(ring,False)
                ring.activate()
                bound(impact,1)
                duration=spell.get_editor_property('BlastImpactDuration')
                t0=u.GameplayStatics.get_time_seconds(self.world)
                for frame in range(18):
                    yield
                    if ring and u.GameplayStatics.get_time_seconds(self.world)-t0>=duration:
                        ring.destroy_component(ring)
                        ring=None
                    if frame in [3,7,10,16]:
                        path=Path(u.Paths.project_saved_dir(),'Screenshots',f'Ring_{self.run_id}_{frame}.png').resolve()
                        u.SystemLibrary.execute_console_command(self.world, f'HighResShot 1 filename="{path.as_posix()}"', self.pc)
                        self.report['screenshots']['ring'+str(frame)]=str(path)
                if ring:ring.destroy_component(ring)
                yield from self.delay(.8)
                def sample():
                    data=u.RenderingLibrary.read_render_target_raw_pixel_area(self.hero,rt,0,0,rt.size_x,rt.size_y,normalize=False)
                    pts=[(i%rt.size_x,i//rt.size_x,abs(v.r)+abs(v.g)) for i,v in enumerate(data) if v.b>.01]
                    if not pts:return (0,0,0)
                    return (len(pts),max(x for x,y,v in pts)-min(x for x,y,v in pts),max(v for x,y,v in pts))
                blank=sample()
                ring=u.NiagaraFunctionLibrary.spawn_system_at_location(self.hero,impact,loc,auto_activate=False)
                assert binding.bind_niagara(ring,False)
                ring.activate()
                samples=[]
                t0=u.GameplayStatics.get_time_seconds(self.world)
                for i in range(12):
                    yield
                    elapsed=u.GameplayStatics.get_time_seconds(self.world)-t0
                    if elapsed>=duration:break
                    samples.append((*sample(),round(elapsed,3)))
                ring.destroy_component(ring)
                self.report['ring_samples']=[blank]+samples
                self.save()
                widths=[w for n,w,v,t in samples if n>0 and v>0]
                assert blank[0]==0 and widths and max(widths)>widths[0]*1.25,(blank,samples)
                assert all(b>=a-2 for a,b in zip(widths,widths[1:])),samples
                yield from self.delay(.8)
                assert sample()[0]==0
                self.case('Isolated ring expands and stops writing',first_width=widths[0],peak_width=max(widths))
        yield from self.wait(lambda:not active(impact),'burst_retired',2)
        yield from self.delay(.4)
        lib=u.get_default_object(u.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
        inputs=lib.call_method('GetLocalPlayerSubsystem',args=(self.pc,u.EnhancedInputLocalPlayerSubsystem.static_class()))
        action=u.load_asset('/Game/Input/Actions/IA_HeavyAttack')
        def press(value):inputs.inject_input_vector_for_action(action,u.Vector(value,0,0),[],[])
        def heavy():return u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendRangedProjectile)
        press(1)
        yield
        press(0)
        yield from self.wait(lambda:not magic.has_blast_charge(),'consume',3)
        yield from self.wait(lambda:bool(heavy()),'heavy_shot',3)
        radius=heavy()[0].get_component_by_class(u.SphereComponent).get_unscaled_sphere_radius()
        profile=u.load_asset('/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Configuration/DA_Archer_AzureDemonGirl')
        normal=profile.get_editor_property('ranged_heavy_attack').get_editor_property('projectile_radius')
        self.case('Short tap fires heavy arrow and consumes charge',shots=len(heavy()),radius=radius,normal=normal)
        assert abs(radius-normal*1.5)<.01,(radius,normal)
        yield from self.wait(lambda:not heavy(),'heavy_retire',6)
        yield from self.delay(.6)
        press(1)
        yield
        press(0)
        yield from self.delay(.65)
        assert not heavy() and not magic.has_blast_charge()
        self.case('Second quick tap no longer fires')
u._blast=BlastStepCheck('BlastStepPIE.json')
