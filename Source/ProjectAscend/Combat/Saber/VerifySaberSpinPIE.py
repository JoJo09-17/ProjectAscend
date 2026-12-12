import unreal,time,json,traceback
from pathlib import Path

class SpinCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase=0;self.deadline=time.monotonic()+65;self.next_press=0;self.loop_start=None;self.stop=False
        self.report={'stages':[],'samples':[],'ascent':[]}
        self.handle=unreal.register_slate_post_tick_callback(self.tick);self.level.editor_request_begin_play()
    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle);self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'SaberSpinPIE.json').write_text(json.dumps(self.report,indent=2))
        print('SABER_SPIN_PIE',self.report)
    def tick(self,dt):
        try:
            now=time.monotonic();assert now<self.deadline,'PIE timeout'
            if self.phase==0:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                self.hero=self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:return
                hud=[w for w in unreal.WidgetLibrary.get_all_widgets_of_class(self.world,unreal.AscendAbilitySystemWidget,False) if w.get_class().get_name()=='WBP_MainHUD_C']
                if not hud:return
                self.hud=hud[0];self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                skill=self.combat.get_primary_melee_skill_profile()
                assert skill and skill==self.combat.profile.saber_skill1 and len(skill.stages)==4,'PIE must use the configured four-stage Saber skill'
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    enemy.set_actor_tick_enabled(False);enemy.set_actor_enable_collision(False)
                    ai=enemy.get_controller()
                    if ai:
                        brain=ai.get_component_by_class(unreal.BrainComponent)
                        if brain:brain.stop_logic('Saber spin verification')
                self.energy=self.hero.get_component_by_class(unreal.AscendElementComponent)
                unreal.SystemLibrary.execute_console_command(self.world,'ascend.Energy.SpawnOrb 1 0',self.pc);self.phase=1
            elif self.phase==1:
                orb=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnergyOrb)[-1]
                orb.set_editor_property('energy',100);orb.set_actor_location(self.energy.get_absorb_anchor(),False,True)
                self.energy.set_absorbing(True);self.phase=2
            elif self.phase==2:
                if self.hud.get_current_mana()<100:return
                self.energy.set_absorbing(False)
                # Possession/HUD can be ready before the pawn lands on the first PIE frames.
                self.movement=self.hero.get_component_by_class(unreal.CharacterMovementComponent)
                if self.movement.movement_mode!=unreal.MovementMode.MOVE_WALKING:return
                if not self.combat.request_primary_melee_skill():return
                self.start_z=self.hero.get_actor_location().z
                self.report['initial_position']=str(self.hero.get_actor_location())
                self.report['initial_z']=self.start_z
                self.phase=3
            else:
                stage=self.combat.get_primary_melee_skill_stage()
                if not self.report['stages'] or self.report['stages'][-1]!=stage:
                    self.report['stages'].append(stage)
                if stage==0:
                    self.report['ascent'].append(self.hero.get_actor_location().z-self.start_z)
                if stage==3:
                    assert self.movement.movement_mode==unreal.MovementMode.MOVE_WALKING,'Recovery played before landing'
                if stage==2:
                    if self.loop_start is None:self.loop_start=now
                    assert self.hud.get_current_mana()==100,'Whiffs consumed energy'
                    z=self.hero.get_actor_location().z
                    if not self.stop:
                        assert z-self.start_z>300,'Uppercut did not lift the capsule'
                        assert self.movement.movement_mode==unreal.MovementMode.MOVE_FLYING,'Loop did not hover'
                    self.report['samples'].append({'t':round(now-self.loop_start,3),'energy':self.hud.get_current_mana(),'z':z,'hovering':not self.stop})
                    if now-self.loop_start>3:self.stop=True
                if not self.stop and now>=self.next_press and 0<=stage<=2:
                    self.pc.fire_light_attack();self.next_press=now+.1
                if stage==-1:
                    # Slate sampling can miss the 0.12-second entry during a long frame.
                    # Native automation checks both entry transitions with real montage advances.
                    assert self.stop and self.report['stages'] in ([0,1,2,3,-1],[0,2,3,-1]),self.report['stages']
                    assert not self.combat.is_damage_window_open()
                    heights=[s['z'] for s in self.report['samples'] if s['hovering']]
                    assert max(heights)-min(heights)<3,'Hover capsule drifted vertically'
                    assert max(self.report['ascent'])>300,'Uppercut ascent was skipped'
                    self.report['final_position']=str(self.hero.get_actor_location())
                    self.report['landing_height_delta_cm']=self.hero.get_actor_location().z-self.start_z
                    # Root motion can finish on a different floor height in the
                    # active map; validate grounded recovery, not a flat-map Z.
                    assert self.movement.movement_mode==unreal.MovementMode.MOVE_WALKING,'Did not return to grounded movement'
                    self.report['rise_cm']=max(self.report['ascent'])
                    self.report['hover_drift_cm']=max(heights)-min(heights)
                    self.report['status']='passed';self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()
unreal._saber_spin_check=SpinCheck()
