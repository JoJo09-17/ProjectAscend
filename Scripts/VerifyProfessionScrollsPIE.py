"""Graphical profession/element equipment and real-contact weapon spell checks.

Unique saves, transient pawns/targets, deterministic loot weights. No personal-save edits.
"""
from pathlib import Path
import unreal
assert '-nullrhi' not in unreal.SystemLibrary.get_command_line().lower()
source=Path(unreal.Paths.project_dir(),'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py')
scope={'__name__':'profession_scroll_fixture'}
exec(compile(source.read_text(encoding='utf8').partition('\n_previous =')[0],str(source),'exec'),scope)

class ProfessionCheck(scope['ScrollProgressionCheck']):
    def __init__(self):
        super().__init__('ProfessionScrollsPIE.json')
        self.report['fixture']='Unique saves; actual drop/pickup/equip/cast paths; transient stationary targets; native Archer player configured from existing Archer DA'

    def place(self,point,yaw=0):
        self.combat.cancel_attack(); self.movement.stop_movement_immediately()
        self.hero.set_actor_location(point,False,True)
        self.hero.set_actor_rotation(unreal.Rotator(0,yaw,0),True)
        self.pc.set_control_rotation(unreal.Rotator(0,yaw,0))
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def switch_role(self,role):
        self.magic.close_spellbook(); self.combat.cancel_attack()
        old=self.hero
        old.set_actor_enable_collision(False); old.set_actor_hidden_in_game(True); old.set_actor_tick_enabled(False)
        cls=unreal.load_class(None,'/Game/Blueprints/'+('BP_AscendFighter' if role=='FIGHTER' else 'BP_AscendPlayerCharacter')+'.'+('BP_AscendFighter_C' if role=='FIGHTER' else 'BP_AscendPlayerCharacter_C'))
        if role=='ARCHER':cls=unreal.AscendPlayerCharacter
        transform=unreal.Transform(location=self.origin)
        lib=unreal.get_default_object(unreal.GameplayStatics)
        pawn=lib.call_method('BeginDeferredActorSpawnFromClass',args=(self.world,cls,transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        if role=='ARCHER':
            authored=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Saber')
            profile=unreal.AscendPlayerCharacterProfile()
            for key in ['ability_set','default_attributes','element_profile','initial_element','energy_profile','can_absorb_energy',
                        'Player3CProfile','input_mapping','camera_arm_length','camera_fov']:
                profile.set_editor_property(key,authored.get_editor_property(key))
            combat=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
            profile.set_editor_property('combat_profile',combat)
            pawn.set_editor_property('player_profile',profile)
            mesh=pawn.get_component_by_class(unreal.SkeletalMeshComponent)
            mesh.set_skeletal_mesh_asset(unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'))
            mesh.set_anim_instance_class(combat.get_editor_property('locomotion_anim_class'))
        lib.call_method('FinishSpawningActor',args=(pawn,transform,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        self.pc.possess(pawn)
        yield from self.delay(.5)
        self.refresh()
        assert self.hero==pawn and self.magic.get_current_profession()==getattr(unreal.AscendScrollProfession,role)
        self.magic.set_editor_property('allow_configuration_anywhere',True)
        yield from self.wait(lambda:self.elements.set_element(unreal.AscendElement.FIRE),'settle_'+role+'_element',8)
        self.magic.refresh_passive_bonuses()
        unreal.WidgetLibrary.set_input_mode_game_only(self.pc,False)
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        self.place(self.origin)
        yield from self.delay(.2)

    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'initial_world',150)
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        yield from self.delay(.3)
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        yield from self.delay(.4)
        self.origin=self.hero.get_actor_location()
        self.magic.set_editor_property('allow_configuration_anywhere',True)
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        catalog=self.book.get_catalog()
        progression=catalog.get_editor_property('progression_profile')
        for key,value in [('normal_experience',5000),('normal_drop_chance',1.)]:
            self.restore_settings+=((progression,key,progression.get_editor_property(key)),)
            progression.set_editor_property(key,value)
        for scroll in catalog.get_editor_property('scrolls'):
            self.restore_settings+=((scroll,'drop_weight',scroll.get_editor_property('drop_weight')),)
            scroll.set_editor_property('drop_weight',.000001)
        for sid in ['flame-ring','hearth-spark','flowing-fire-fan','bellows-bell']:
            selected=catalog.find_scroll(sid); selected.set_editor_property('drop_weight',1000000.)
            self.place(self.origin)
            enemy=unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
            assert unreal.AscendMagicUITestLibrary.apply_player_progression_damage(enemy,10000.)
            enemy.destroy_actor()
            item=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendDroppedScroll)
                if str(a.get_scroll().get_editor_property('spell_id'))==sid)
            assert not self.book.is_learned(sid)
            self.place(item.get_actor_location()+unreal.Vector(-140,0,90))
            yield from self.delay(.2)
            assert item.try_collect(self.hero) and self.book.is_learned(sid)
            selected.set_editor_property('drop_weight',.000001)
            self.case('Physical pickup learns a level-eligible cross-profession scroll: '+sid)
        self.place(self.origin)
        assert not self.magic.equip_scroll(2,'flame-ring')
        assert self.magic.equip_scroll(2,'hearth-spark')
        self.case('Saber rejects Fighter equipment and accepts its own sword art')
        yield from self.switch_role('FIGHTER')
        assert self.book.get_scroll_for_slot(2) is None
        assert self.magic.equip_scroll(2,'flame-ring') and self.magic.equip_passive_scroll(1,'bellows-bell')
        assert self.magic.equip_scroll(1,'ember-star')
        assert not self.magic.equip_scroll(3,'water-bead')
        self.case('Fighter uses its own slots, keeps common spells, and rejects a wrong element')
        self.magic.toggle_spellbook(); yield from self.delay(.3)
        widget=next(w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendSpellbookWidget,False) if w.is_in_viewport())
        ids=[str(x) for x in widget.get_visible_scroll_ids()]
        assert 'flame-ring' in ids and 'ember-star' in ids and 'hearth-spark' not in ids and 'flowing-fire-fan' not in ids
        yield from self.screenshot('fighter_profession_book')
        self.magic.close_spellbook(); yield from self.delay(.2)
        self.place(self.origin)
        target=unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
        target.set_actor_location(self.origin+unreal.Vector(110,0,0),False,True)
        target.set_actor_tick_enabled(False)
        health=unreal.get_default_object(unreal.WidgetLibrary).call_method('Create',args=(self.world,unreal.AscendAbilitySystemWidget.static_class(),self.pc))
        assert health.initialize_ability_system_widget(unreal.AbilitySystemLibrary.get_ability_system_component(target))
        assert unreal.AscendMagicUITestLibrary.set_player_elemental_energy(100.)
        assert self.magic.request_cast_slot(2),str(self.magic.get_last_cast_failure())
        # Keyboard/mouse casts deliberately resolve the current cursor aim.
        # Place this stationary contact fixture along that resolved direction
        # before the first animation tick, independent of the desktop cursor.
        target.set_actor_location(self.hero.get_actor_location()+self.hero.get_actor_forward_vector()*110,False,True)
        cost=self.magic.get_effective_energy_cost(catalog.find_scroll('flame-ring'))
        assert abs(unreal.AscendMagicUITestLibrary.get_player_elemental_energy()-(100-cost))<.01
        changes=[]; paused=False; previous=100.; start=unreal.GameplayStatics.get_time_seconds(self.world)
        while self.combat.is_attacking():
            current=health.get_current_health()
            if current!=previous:changes.append(current);previous=current
            paused|=self.hero.get_editor_property('custom_time_dilation')<.5
            assert unreal.GameplayStatics.get_time_seconds(self.world)-start<5
            yield
        assert len(changes)>=2 and paused,(changes,paused)
        self.case('Fighter scroll deals separate real-contact hits and impact pauses',health_changes=changes)
        target.destroy_actor()
        self.place(self.origin)
        yield from self.switch_role('ARCHER')
        assert self.book.get_scroll_for_slot(2) is None and self.book.get_passive_scroll_for_slot(1) is None
        assert self.magic.equip_scroll(2,'flowing-fire-fan')
        assert not self.magic.equip_scroll(3,'hearth-spark')
        assert unreal.AscendMagicUITestLibrary.set_player_elemental_energy(100.)
        assert self.magic.request_cast_slot(2),str(self.magic.get_last_cast_failure())
        self.case('Archer has isolated equipment and can fire its exclusive volley')
        yield from self.delay(1.)
        yield from self.switch_role('SABER')
        assert str(self.book.get_scroll_for_slot(2).get_editor_property('spell_id'))=='hearth-spark'
        assert self.book.get_passive_scroll_for_slot(1) is None
        assert unreal.AscendMagicUITestLibrary.set_player_elemental_energy(100.)
        assert self.magic.request_cast_slot(2),str(self.magic.get_last_cast_failure())
        assert self.combat.is_attacking()
        self.pc.fire_heavy_attack() # Buffer during the weapon art's startup.
        yield from self.wait(lambda:not self.combat.is_fighter_skill_active(),'weapon_art_to_buffered_normal',5)
        assert self.combat.is_attacking(), 'Buffered normal attack must replace the weapon art without Idle'
        self.combat.cancel_attack()
        assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
        self.case('Returning to Saber restores its sword art, chains an early normal input and cancels cleanly')
        yield from self.switch_role('FIGHTER')
        assert str(self.book.get_scroll_for_slot(2).get_editor_property('spell_id'))=='flame-ring'
        assert str(self.book.get_passive_scroll_for_slot(1).get_editor_property('spell_id'))=='bellows-bell'
        assert self.elements.set_element(unreal.AscendElement.WATER)
        assert self.book.get_scroll_for_slot(2) is None
        assert self.elements.set_element(unreal.AscendElement.FIRE)
        assert str(self.book.get_scroll_for_slot(2).get_editor_property('spell_id'))=='flame-ring'
        self.case('Fighter equipment survives profession and element round trips')

unreal._profession_scroll_check=ProfessionCheck()
