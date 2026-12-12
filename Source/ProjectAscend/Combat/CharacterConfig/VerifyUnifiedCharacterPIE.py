"""Exercise the unified component's inherited tick and GAS/HUD integration in the real map."""
import unreal,time,json,traceback
from pathlib import Path

class UnifiedCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase=0;self.deadline=time.monotonic()+65;self.report={}
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()
    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'UnifiedCharacterPIE.json').write_text(json.dumps(self.report,indent=2))
        print('UNIFIED_CHARACTER_PIE',self.report)
    def tick(self,dt):
        try:
            assert time.monotonic()<self.deadline,'PIE timeout'
            if self.phase==0:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                self.hero=self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:return
                hud=[w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendAbilitySystemWidget,False) if w.get_class().get_name()=='WBP_MainHUD_C']
                if not hud:return
                self.hud=hud[0]
                characters=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendCharacterBase)
                for a in characters:
                    components=a.get_components_by_class(unreal.AscendEnergyComponent)
                    assert len(components)==1 and components[0]==a.get_component_by_class(unreal.AscendElementComponent),a.get_name()
                    assert a.get_editor_property('character_profile'),a.get_name()
                    if isinstance(a,unreal.AscendEnemyCharacter):
                        a.set_actor_tick_enabled(False)
                        ai=a.get_controller()
                        if ai:
                            brain=ai.get_component_by_class(unreal.BrainComponent)
                            if brain:brain.stop_logic('Unified character verification')
                self.report['characters_checked']=len(characters)
                self.e=self.hero.get_component_by_class(unreal.AscendElementComponent)
                assert self.e.get_element()==unreal.AscendElement.NONE
                assert self.e.get_editor_property('can_absorb_energy')
                assert not self.hero.apply_character_profile(),'Live reapply must be refused'
                self.initial=self.hud.get_current_mana();self.capacity=self.hud.get_max_mana()
                unreal.SystemLibrary.execute_console_command(self.world,'ascend.Energy.SpawnOrb 1 0',self.pc)
                self.phase=1
            elif self.phase==1:
                orbs=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnergyOrb)
                assert orbs
                self.orb=orbs[-1];self.orb.set_editor_property('energy',15)
                self.orb.set_actor_location(self.e.get_absorb_anchor(),False,True)
                self.e.set_absorbing(True);self.phase=2
            elif self.phase==2:
                if self.e.get_absorbed_orb_count()<1:return
                self.e.set_absorbing(False)
                assert abs(self.hud.get_current_mana()-(self.initial+15))<.01
                assert self.e.set_element(unreal.AscendElement.WATER)
                self.phase=3
            elif self.phase==3:
                assert abs(self.hud.get_max_mana()-self.capacity*1.1)<.01
                assert abs(self.hud.get_current_mana()-(self.initial+15))<.01
                self.report['water_capacity']=self.hud.get_max_mana()
                assert self.e.set_element(unreal.AscendElement.FIRE)
                self.phase=4
            elif self.phase==4:
                assert abs(self.e.get_attack_multiplier()-1.1)<.001
                assert abs(self.hud.get_max_mana()-self.capacity)<.01
                assert abs(self.hud.get_current_mana()-(self.initial+15))<.01
                self.report['energy_after_absorb_and_switch']=self.hud.get_current_mana()
                self.report['status']='passed';self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()
unreal._unified_character_check=UnifiedCheck()
