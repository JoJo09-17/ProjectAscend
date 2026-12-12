"""Journey character selection and Archer hold/release through actual player input actions."""
from pathlib import Path
import unreal

source = Path(unreal.Paths.project_dir(),'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py')
scope = {'__name__':'archer_choice_fixture'}
exec(compile(source.read_text(encoding='utf8').partition('\n_previous =')[0], str(source),'exec'),scope)

class CharacterCheck(scope['ScrollProgressionCheck']):
    def select(self, index, role):
        assert self.director.toggle_menu_for_world(self.world)
        assert self.director.choose_menu_entry(self.director.get_menu_entry_count()-1)
        assert str(self.director.get_menu_title())=='选择角色'
        if index==2:
            yield from self.screenshot('character_select')
        old=self.hero
        assert self.director.choose_menu_entry(index)
        def arrived():
            return self.ready('L_Tianqiong') and self.hero!=old and self.hero.get_class().get_name()=='BP_Ascend'+role+'_C'
        yield from self.wait(arrived,'spawn_'+role,60)
        assert str(self.journey.get_profession_id())==role
        self.case('Journey menu loads playable '+role)

    def run(self):
        self.report['fixture']='Isolated Journey saves, real menu selection, live Archer action/animation/projectile paths'
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'ready',150)
        yield from self.select(1,'Fighter')
        yield from self.select(2,'Archer')
        self.level.editor_request_end_play()
        yield from self.wait(lambda:self.editor.get_game_world() is None,'end_for_reload')
        yield from self.delay(.5)
        self.level.editor_request_begin_play()
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'disk_resume',150)
        assert self.hero.get_class().get_name()=='BP_AscendArcher_C'
        body=self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        assert body.get_skeletal_mesh_asset().get_name()=='SK_AzureDemonGirl_Archer'
        self.case('Disk continuation spawns selected Archer')
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        yield from self.delay(.5)
        anim=self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
        profile=self.combat.get_editor_property('profile')
        draw=profile.get_editor_property('bow_draw_montage')
        release=profile.get_editor_property('bow_release_montage')
        assert draw and release
        def arrows():
            return {a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendRangedProjectile) if a.get_owner()==self.hero}
        def seconds():
            return unreal.GameplayStatics.get_time_seconds(self.world)
        for button, held in [('IA_HeavyAttack',.035),('IA_HeavyAttack',.55),('IA_GamepadHeavyAttack',max(2.0,draw.get_play_length()+.3))]:
            yield from self.wait(lambda:anim.get_current_active_montage() is None,'idle',10)
            action=unreal.load_asset('/Game/Input/Actions/'+button)
            def inject(value):
                self.inputs.inject_input_vector_for_action(action,unreal.Vector(value,0,0),[],[])
            seen=arrows()
            stance=self.hero.get_actor_location()
            start=seconds()
            while anim.get_current_active_montage()!=draw:
                assert seconds()-start<3,'Draw did not start on '+button
                inject(1)
                yield
            start=seconds()
            while seconds()-start<held:
                assert anim.get_current_active_montage()==draw and not arrows()-seen
                if held>1:
                    assert (self.hero.get_actor_location()-stance).length()<2,'Draw moved the capsule'
                    root=body.get_socket_location('root')-stance
                    hips=body.get_socket_location('pelvis')-stance
                    assert root.x**2+root.y**2<4 and hips.x**2+hips.y**2<30**2,(root,hips)
                inject(1)
                yield
            if held<.1:
                inject(0)
                yield from self.delay(.5)
                assert not arrows()-seen and anim.get_current_active_montage() is None
                self.case('Quick heavy tap cancels without a shot or legacy stage')
                continue
            if held>1:
                path=Path(unreal.Paths.project_saved_dir(),'Screenshots','AzureArcher_FullDraw.png').resolve()
                assert unreal.AscendBuildUITestLibrary.capture_build_ui_screenshot(str(path))
                self.report['screenshots']['azure_full_draw']=str(path)
            target=unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
            target.set_actor_location(self.hero.get_actor_location()+self.hero.get_actor_forward_vector()*500,False,True)
            health=unreal.get_default_object(unreal.WidgetLibrary).call_method('Create',args=(self.world,unreal.AscendAbilitySystemWidget.static_class(),self.pc))
            assert health.initialize_ability_system_widget(unreal.AbilitySystemLibrary.get_ability_system_component(target))
            inject(0)
            yield from self.wait(lambda:anim.get_current_active_montage() not in (draw,None),'release',4)
            shot=anim.get_current_active_montage()
            assert shot==release
            if held<1:
                yield from self.wait(lambda:bool(arrows()-seen),'charged_arrow_in_flight',3)
                released=arrows()-seen
                assert len(released)==1 and anim.get_current_active_montage()==release
                dodge=unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge')
                self.inputs.inject_input_vector_for_action(dodge,unreal.Vector(1,0,0),[],[])
                yield
                assert anim.get_current_active_montage() in list(profile.dodge.directional),'Dodge did not take over release recovery'
                self.inputs.inject_input_vector_for_action(dodge,unreal.Vector(),[],[])
            yield from self.wait(lambda:health.get_current_health()<100,'heavy_arrow_hits',4)
            damage=100-health.get_current_health()
            self.case('Partial charge' if held<1 else 'Full draw held through loop',button=button,damage=damage)
            if held<1:
                base=damage
                assert not (arrows()-seen-released)
                self.case('Dodge replaces the release roll and the original arrow hits its target')
            else:
                # GAS adds character attack to the arrow's own damage.
                assert damage>base>0,(damage,base)
            target.destroy_actor()
            if held>1:
                deadline=seconds()+6
                while anim.get_current_active_montage()==release:
                    hips=body.get_socket_location('pelvis')-self.hero.get_actor_location()
                    assert hips.x**2+hips.y**2<30**2,(hips,'Mesh drifted from capsule during roll')
                    assert seconds()<deadline
                    yield
                distance=(self.hero.get_actor_location()-stance).length()
                assert 140<distance<470,('Roll must carry the capsule',distance)
                self.case('Original finisher roll carries capsule and mesh together',distance_cm=distance)
            yield from self.wait(lambda:anim.get_current_active_montage() is None,'natural_recovery',8)
            yield from self.delay(1.2)
        # Cancel while the button is still held; the following release must stay inert.
        action=unreal.load_asset('/Game/Input/Actions/IA_GamepadHeavyAttack')
        dodge=unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge')
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
        yield
        assert anim.get_current_active_montage()==draw
        seen=arrows()
        before=self.hero.get_actor_location()
        self.move_value=unreal.Vector(1,0,0)
        # Let Enhanced Input process the stick before the dodge button edge.
        for _ in range(4):
            self.inputs.inject_input_vector_for_action(self.move_action,unreal.Vector(1,0,0),[],[])
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
        self.inputs.inject_input_vector_for_action(dodge,unreal.Vector(1,0,0),[],[])
        yield
        self.move_value=None
        self.inputs.inject_input_vector_for_action(self.move_action,unreal.Vector(),[],[])
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(),[],[])
        yield from self.delay(.6)
        distance=(self.hero.get_actor_location()-before).length()
        assert distance>80 and not arrows()-seen,(distance,arrows()-seen)
        yield from self.wait(lambda:anim.get_current_active_montage() is None,'dodge recovery',5)
        self.case('Directional dodge cancels draw without firing on release')
        # Cancelling a nocked arrow on opening the menu must consume the eventual release.
        action=unreal.load_asset('/Game/Input/Actions/IA_GamepadHeavyAttack')
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
        yield
        assert anim.get_current_active_montage()==draw,(str(anim.get_current_active_montage()),str(self.movement.get_editor_property('movement_mode')),str(self.hero.get_actor_location()))
        assert self.director.toggle_menu_for_world(self.world)
        self.director.close_menu()
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(),[],[])
        seen=arrows()
        yield from self.delay(.8)
        assert anim.get_current_active_montage() is None and not arrows()-seen
        self.case('Menu cancels held arrow')
        self.pc.fire_light_attack()
        light=anim.get_current_active_montage()
        assert light and light!=draw
        # Feed the next two light inputs early, checking each actual accepted stage.
        lights=[row.montage for row in profile.ranged_light_stages]
        for ordinal in (1,2):
            self.pc.fire_light_attack()
            yield from self.wait(lambda:anim.get_current_active_montage()==lights[ordinal],'light '+str(ordinal+1),4)
        light=lights[2]
        state=self.combat.get_combo_hud_state()
        assert list(state.routes[0].inputs)==[0,0,0,2] and state.routes[0].accepted_count==3
        hud=next(w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendCombatHUDWidget,False) if w.is_in_viewport())
        yield from self.wait(lambda:hud.get_displayed_combo().routes and hud.get_displayed_combo().routes[0].accepted_count==3,'visible combo prefix',2)
        yield from self.screenshot('archer_three_light_hold_hint')
        deadline=seconds()+4
        while anim.get_current_active_montage()!=draw:
            assert anim.get_current_active_montage()==light and seconds()<deadline
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        start=seconds()
        while seconds()-start<.45:
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        assert self.combat.get_combo_hud_state().routes[0].accepted_count==4
        # Release the fourth attack, then try an illegal X during its windup.
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(),[],[])
        yield
        shot=anim.get_current_active_montage()
        assert shot==release
        # X during the Y finisher must neither interrupt it nor start when its window opens.
        self.pc.fire_light_attack()
        deadline=seconds()+6
        while anim.get_current_active_montage():
            assert anim.get_current_active_montage()==release and seconds()<deadline
            yield
        yield from self.delay(.35)
        assert anim.get_current_active_montage() is None
        self.case('XXX to held Y is legal; an X during its release does not chain')
        # Press Y early on light one, hold past recovery, and release. Neither edge may attack.
        self.pc.fire_light_attack()
        assert anim.get_current_active_montage()==lights[0]
        deadline=seconds()+6
        while anim.get_current_active_montage():
            assert anim.get_current_active_montage()==lights[0] and seconds()<deadline
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(1,0,0),[],[])
            yield
        self.inputs.inject_input_vector_for_action(action,unreal.Vector(),[],[])
        yield from self.delay(.4)
        assert anim.get_current_active_montage() is None
        self.case('Y pressed during the first light stays rejected through key-up after recovery')
        yield from self.select(0,'Saber')

unreal._archer_select_check=CharacterCheck('ArcherPlayerHeavyPIE.json')

