"""PIE coverage of the released Archer particle variants and their shared Ninja canvas."""
from pathlib import Path
import unreal as u

fixture=Path(u.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={'__name__':'archer_water_fixture'}
exec(compile(fixture.read_text(encoding='utf8').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class WaterCheck(scope['CharacterCheck']):
    MAP = '/Game/Maps/DevelopmentMap'

    def screenshot(self, label):
        path = Path(u.Paths.project_saved_dir(), 'Screenshots', f'DevelopmentMap_{self.run_id}_{label}.png').resolve()
        u.SystemLibrary.execute_console_command(self.world, f'HighResShot 1 filename="{path.as_posix()}"', self.pc)
        yield from self.wait(lambda: path.exists() and path.stat().st_size > 0, 'capture_' + label, 15)
        self.report['screenshots'][label] = str(path)
        self.save()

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
        library = u.get_default_object(u.load_class(None, '/Script/Engine.SubsystemBlueprintLibrary'))
        self.inputs = library.call_method('GetLocalPlayerSubsystem', args=(self.pc, u.EnhancedInputLocalPlayerSubsystem.static_class()))
        u.WidgetLibrary.set_input_mode_game_only(self.pc, False)
        assert self.elements.set_element(u.AscendElement.WATER)
        canvas=self.hero.get_component_by_class(u.FluidNinjaCppComponent)
        self.report['fixture']='Playable Archer, original Niagara projectile spawning and player Ninja canvas'
        def ninja_targets(sim):
            material = sim.get_editor_property('OutputMaterials')[sim.get_editor_property('OutputMaterialSelected')]
            expected = canvas.get_editor_property('WaterPreset').get_editor_property('CanvasMaterial') if sim == canvas else u.load_asset('/Game/ArtAsset/VFX/Niagara/Archer/Water/Materials/M_Archer_WaterCharge')
            assert material == expected, (material, expected)
            assert ('SMOKE' if sim==canvas else 'CANVAS') in str(sim.get_editor_property('SimulationMode')).upper()
            targets = sim.get_editor_property('RenderTargetsMap')
            if sim == canvas:
                assert 'RT_FlipMass' not in targets and 'RT_FlipMarkers' not in targets
            else:
                assert 'RT_FlipMass' in targets and 'RT_FlipMarkers' in targets
            assert 'RT_Advection' in targets and 'RT_PressureDivergence' in targets
            return targets
        composite = ninja_targets(canvas)['RT_Composite']
        assert canvas.get_editor_property('UsePressureSolver1__DefaultIs2_')
        assert not canvas.get_editor_property('LOD1_ReduceSimQuality')
        assert canvas.get_editor_property('PressureSolver1_MaxIterations')==10
        self.case('Water arrows use Native Jacobi', passes=18, width=composite.size_x, height=composite.size_y)
        u.WidgetLibrary.set_focus_to_game_viewport()
        width,height=self.pc.get_viewport_size()
        self.pc.set_mouse_location(int(.78*width),int(.4*height))
        def particles(kind):
            asset=u.load_asset('/Game/ArtAsset/VFX/Niagara/Archer/Water/NS_Archer_'+kind+'Attack_WaterArrow')
            return next((c for c in u.ObjectIterator(u.NiagaraComponent) if c.get_asset()==asset and c.get_world()==self.world and c.is_active()
                         and c.get_attach_parent() and isinstance(c.get_attach_parent().get_owner(), u.AscendRangedProjectile)),None)
        self.pc.fire_light_attack()
        yield from self.wait(lambda:particles('Light'),'light_particles',8)
        fx=particles('Light')
        binding=fx.get_variable_float('NinjaCanvasEnabled')
        self.report['light_binding']=str(binding)
        assert (binding[0] if isinstance(binding,tuple) else binding)>.5
        assert not u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendArrowFluidTrail)
        for _ in range(3):yield
        yield from self.screenshot('light_water_particles')
        def peak(rt,channel):
            pixels=u.RenderingLibrary.read_render_target_raw_pixel_area(self.hero,rt,0,0,rt.size_x,rt.size_y,normalize=False)
            return max(getattr(v,channel) for v in pixels)
        density_peak=peak(ninja_targets(canvas)['RT_Composite'],'b')
        assert density_peak>0,density_peak
        self.case('Light particle system bound to the player canvas and Native density read back',max_density=density_peak)
        yield from self.delay(1.6)
        action=u.load_asset('/Game/Input/Actions/IA_HeavyAttack')
        def gathers():
            return [a for a in u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendBowChargeWater)
                    if a.get_owner()==self.hero]
        def charge_buffers(actor):
            capture=actor.get_component_by_class(u.SceneCaptureComponent2D)
            sim=actor.get_component_by_class(u.FluidNinjaCppComponent)
            targets=ninja_targets(sim)
            return capture.texture_target,targets['RT_Composite'],targets['RT_FlipMass']
        def assert_cleared(buffers,uv):
            layer,composite,mass=buffers
            def sample(rt,x,y):
                return u.RenderingLibrary.read_render_target_raw_uv(self.hero,rt,x,y,normalize=False)
            for x,y in [(uv.x,uv.y),(.25,.25),(.75,.25),(.25,.75),(.5,.5),(.75,.75)]:
                pixel=sample(layer,x,y)
                assert max(abs(pixel.r),abs(pixel.g),abs(pixel.b),abs(1.-pixel.a))<.001,('visible charge layer',pixel)
            assert sample(composite,uv.x,uv.y).b==0 and sample(mass,uv.x,uv.y).r==0, 'stale charge simulation'
        def hold(value):
            self.inputs.inject_input_vector_for_action(action,u.Vector(value,0,0),[],[])
        start=u.GameplayStatics.get_time_seconds(self.world)
        anchor=None
        gathered=False
        shot=Path(u.Paths.project_saved_dir(),'Screenshots',f'DevelopmentMap_{self.run_id}_water_charge.png').resolve()
        while u.GameplayStatics.get_time_seconds(self.world)-start<2.5:
            hold(1)
            age=u.GameplayStatics.get_time_seconds(self.world)-start
            if age>.7 and anchor is None and gathers():
                anchor=self.pc.player_camera_manager.get_camera_location()
                self.hero.set_actor_location(self.hero.get_actor_location()+self.pc.player_camera_manager.get_actor_right_vector()*75,False,True)
            if age>1.5 and not gathered:
                layers=gathers()
                assert len(layers)==1,('charge layers', layers)
                assert not u.GameplayStatics.get_all_actors_of_class(self.world,u.AscendBowChargeFire)
                assert not any(c.get_name()=='BowFrontChargeEffect' and c.is_active()
                               for c in self.hero.get_components_by_class(u.NiagaraComponent))
                bow=next(c for c in self.hero.get_components_by_class(u.SkeletalMeshComponent)
                         if c.does_socket_exist('Weapon_Bow_R'))
                profile=self.hero.get_component_by_class(u.AscendMeleeCombatComponent).get_editor_property('profile')
                spawn_diameter=profile.get_editor_property('WaterChargeDiameterCm')
                assert spawn_diameter>109, ('water spawn diameter',spawn_diameter)
                grip=bow.get_socket_transform('Weapon_Bow_R',u.RelativeTransformSpace.RTS_WORLD)
                tip=grip.translation + grip.rotation.rotate_vector(profile.get_editor_property('WaterChargeTipOffset'))
                sim=layers[0].get_component_by_class(u.FluidNinjaCppComponent)
                assert sim.get_editor_property('bScreenSpaceFire') and sim.get_editor_property('bSimulateInViewportUV')
                capture=layers[0].get_component_by_class(u.SceneCaptureComponent2D)
                assert capture and capture.texture_target and not sim.get_editor_property('bFollowCanvasMovement')
                camera_travel=(self.pc.player_camera_manager.get_camera_location()-anchor).length()
                assert camera_travel>5,('camera remained stationary',camera_travel)
                uv=layers[0].get_editor_property('GatherTargetUV')
                screen=self.pc.project_world_location_to_screen(tip,True)
                w,h=self.pc.get_viewport_size()
                error=((uv.x*w-screen.x)**2+(uv.y*h-screen.y)**2)**.5
                assert error<8,('screen-space arrowhead error in pixels',error)
                field=sim.get_editor_property('RenderTargetsMap')['RT_Composite']
                center=u.RenderingLibrary.read_render_target_raw_uv(self.hero,field,uv.x,uv.y,normalize=False)
                charge_system=u.load_asset('/Game/ArtAsset/VFX/Niagara/Archer/Water/NS_Archer_WaterCharge')
                source=next(c for c in layers[0].get_components_by_class(u.NiagaraComponent) if c.get_asset()==charge_system)
                assert source.is_active()
                assert not sim.get_editor_property('UseRenderTargetAsInput')
                assert field != canvas.get_editor_property('RenderTargetsMap')['RT_Composite']
                assert center.b>.1,('Niagara-fed arrowhead density',center)
                buffers=charge_buffers(layers[0])
                self.case('Water gathers at the arrowhead during a held draw',spawn_radius_cm=spawn_diameter*.5, central_mass=center.b, arrowhead_error_px=error,camera_travel_cm=camera_travel)
                u.SystemLibrary.execute_console_command(self.world,f'HighResShot 1 filename="{shot.as_posix()}"',self.pc)
                gathered=True
            yield
        assert gathered and shot.is_file()
        self.report['screenshots']['water_charge']=str(shot)
        hold(0)
        yield from self.wait(lambda:not gathers(),'released_charge_removed',4)
        assert_cleared(buffers,uv)
        yield from self.screenshot('release_cleared')
        self.case('Release cleared the charge display and FLIP mass')
        yield from self.wait(lambda:particles('Heavy'),'heavy_particles',8)
        assert not gathers(), 'water charge continued after release'
        heavy_binding = particles('Heavy').get_variable_float('NinjaCanvasEnabled')
        assert (heavy_binding[0] if isinstance(heavy_binding, tuple) else heavy_binding) > .5
        for _ in range(3):yield
        yield from self.screenshot('heavy_water_particles')
        self.case('Heavy water Niagara spawned by release')
        yield from self.delay(1.6)
        start=u.GameplayStatics.get_time_seconds(self.world)
        while not gathers():
            assert u.GameplayStatics.get_time_seconds(self.world)-start<4
            hold(1)
            yield
        while u.GameplayStatics.get_time_seconds(self.world)-start<1.4:
            hold(1)
            yield
        buffers=charge_buffers(gathers()[0])
        uv=gathers()[0].get_editor_property('GatherTargetUV')
        assert u.RenderingLibrary.read_render_target_raw_uv(self.hero,buffers[1],uv.x,uv.y,normalize=False).b>.1
        anim=self.hero.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance()
        anim.montage_stop(.1,anim.get_current_active_montage())
        hold(0)
        yield from self.wait(lambda:not gathers(),'interrupted_water_charge_removed',4)
        assert_cleared(buffers,uv)
        yield from self.screenshot('interrupt_cleared')
        self.case('Draw interruption cleared the second charge display and FLIP mass')
        yield from self.wait(lambda:self.elements.set_element(u.AscendElement.FIRE),'restore_fire',15)
        assert 'SMOKE' in str(canvas.get_editor_property('SimulationMode')).upper()
        assert not canvas.get_editor_property('UsePressureSolver1__DefaultIs2_')
        self.case('Fire solver restored')

u._archer_water_check=WaterCheck('DevelopmentMapArcherWaterPIE.json')

