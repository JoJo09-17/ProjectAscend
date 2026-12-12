import unreal,time,json,traceback
from pathlib import Path

class CrystalCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.report={'selections':[]}; self.started=False; self.phase=0;self.index=0
        self.deadline=time.monotonic()+70;self.next=time.monotonic()+.5
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'ElementCrystalsPIE.json').write_text(json.dumps(self.report,ensure_ascii=False,indent=2),encoding='utf-8')
        print('ELEMENT_CRYSTALS_PIE',self.report)

    def press(self,value):
        assert unreal.AscendElementCrystal.inject_interaction_input(self.world,bool(value))

    def tick(self,dt):
        if time.monotonic()<self.next:return
        self.next=time.monotonic()+.6
        try:
            assert time.monotonic()<self.deadline,'PIE timeout'
            if not self.started:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                if not self.pc or not self.pc.get_controlled_pawn():return
                self.hero=self.pc.get_controlled_pawn()
                self.elements=self.hero.get_component_by_class(unreal.AscendElementComponent)
                self.move=self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                self.crystals=sorted(unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendElementCrystal),key=lambda a:a.get_actor_location().y)
                assert len(self.crystals)==5
                assert self.elements.get_element()==unreal.AscendElement.NONE
                self.hud=next(w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendAbilitySystemWidget,False) if w.get_class().get_name()=='WBP_MainHUD_C')
                self.affinity=unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendElementAffinityWidget,False)[0]
                self.base_speed=self.hud.get_attack_speed();self.base_capacity=self.hud.get_max_mana()
                self.camera=self.hero.get_component_by_class(unreal.CameraComponent)
                self.camera.set_editor_property('absolute_location',True);self.camera.set_editor_property('absolute_rotation',True)
                center=self.crystals[2].get_actor_location()
                eye=center+unreal.Vector(-1150,-100,1100)
                self.camera.set_editor_property('relative_location',eye)
                self.camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(eye,center+unreal.Vector(0,0,60)))
                self.started=True
            # Keep test-only enemies from interrupting the controlled interaction sequence.
            for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                enemy.set_actor_tick_enabled(False)
                if enemy.get_controller():enemy.get_controller().stop_movement();enemy.get_controller().set_actor_tick_enabled(False)
            crystal=self.crystals[self.index]
            element=crystal.get_editor_property('element')
            if self.phase==0:
                p=crystal.get_actor_location()
                self.hero.set_actor_location(p+unreal.Vector(-130,0,98),False,True)
                self.move.stop_movement_immediately()
                self.phase=1
            elif self.phase==1:
                assert crystal.is_in_interaction_range(self.hero)
                assert 'A' in str(crystal.get_interaction_prompt())
                self.press(1.)
                self.phase=2
            elif self.phase==2:
                self.press(0.)
                assert self.elements.get_element()==element,(element,self.elements.get_element())
                assert abs(self.elements.get_affinity(element)-10)<.001
                assert not self.move.is_falling(),'A interaction incorrectly triggered jump'
                sample={'element':str(element),'affinity':self.elements.get_affinity(element),
                        'attack_speed':self.hud.get_attack_speed(),'max_energy':self.hud.get_max_mana(),
                        'attack_multiplier':self.elements.get_attack_multiplier(),
                        'ui':str(self.affinity.get_displayed_affinity_text(element))}
                self.report['selections'].append(sample)
                assert '10%'==sample['ui'],sample
                if element==unreal.AscendElement.WIND:assert abs(sample['attack_speed']-self.base_speed*1.1)<.001,sample
                if element==unreal.AscendElement.WATER:assert abs(sample['max_energy']-self.base_capacity*1.1)<.001,sample
                if element==unreal.AscendElement.FIRE:assert abs(sample['attack_multiplier']-1.1)<.001,sample
                self.press(1.); self.phase=3
            elif self.phase==3:
                self.press(0.)
                assert self.elements.get_affinity(element)==10
                if self.index==4:
                    unreal.SystemLibrary.execute_console_command(self.world,'Shot showui filename=ElementCrystals.png -nosuffix',self.pc)
                    self.phase=4
                else:self.index+=1;self.phase=0
            elif self.phase==4:
                self.report['status']='passed';self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()

unreal._crystal_check=CrystalCheck()
