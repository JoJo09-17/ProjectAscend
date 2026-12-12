"""Live whiff/HUD verification; confirmed-hit charging is covered by RushSkill automation."""
import unreal,time,json,traceback
from pathlib import Path

skill=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny').fighter_skill1
assert skill.rush_energy_cost_per_punch==5
unreal.EditorAssetLibrary.save_loaded_asset(skill,False)

class RushEnergyCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase=0;self.deadline=time.monotonic()+65;self.next_press=0
        self.report={'energy_changes':[],'stages':[]}
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()
    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'FighterRushEnergyPIE.json').write_text(json.dumps(self.report,indent=2))
        print('FIGHTER_RUSH_ENERGY_PIE',self.report)
    def tick(self,dt):
        try:
            now=time.monotonic()
            assert now<self.deadline,'PIE timeout'
            if self.phase==0:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                self.hero=self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:return
                widgets=unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendAbilitySystemWidget,False)
                hud=[w for w in widgets if w.get_class().get_name()=='WBP_MainHUD_C']
                if not hud:return
                self.hud=hud[0]
                assert self.hud.get_current_mana()==0
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    enemy.set_actor_tick_enabled(False)
                    # This scenario must whiff even when the saved map puts a dummy in dash range.
                    enemy.set_actor_enable_collision(False)
                    ai=enemy.get_controller()
                    if ai:
                        brain=ai.get_component_by_class(unreal.BrainComponent)
                        if brain:brain.stop_logic('Fighter resource verification')
                self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                self.combat.set_editor_property('profile',unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny'))
                self.energy=self.hero.get_component_by_class(unreal.AscendEnergyComponent)
                unreal.SystemLibrary.execute_console_command(self.world,'ascend.Energy.SpawnOrb 1 0',self.pc)
                self.phase=1
            elif self.phase==1:
                orbs=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnergyOrb)
                assert orbs,'Expected debug energy orb'
                orb=orbs[-1];orb.set_editor_property('energy',15)
                orb.set_actor_location(self.energy.get_absorb_anchor(),False,True)
                self.energy.set_absorbing(True)
                self.phase=2
            elif self.phase==2:
                if self.hud.get_current_mana()<15:return
                self.energy.set_absorbing(False)
                assert self.hud.get_current_mana()==15
                assert self.combat.request_fighter_skill()
                self.report['energy_changes'].append(15)
                self.rush_started=None
                self.phase=3
            elif self.phase==3:
                stage=self.combat.get_fighter_skill_stage()
                if not self.report['stages'] or self.report['stages'][-1]!=stage:self.report['stages'].append(stage)
                energy=self.hud.get_current_mana()
                if self.report['energy_changes'][-1]!=energy:self.report['energy_changes'].append(energy)
                if now>=self.next_press and stage<=2:
                    self.pc.fire_light_attack();self.next_press=now+.1
                if stage==2:
                    if self.rush_started is None:self.rush_started=now
                    assert energy==15,self.report
                if self.rush_started is not None and now-self.rush_started>3:
                    assert stage==2 and self.report['energy_changes']==[15],self.report
                    self.combat.cancel_attack()
                    assert not self.combat.is_damage_window_open()
                    self.report['status']='passed';self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()

unreal._fighter_rush_energy_check=RushEnergyCheck()
