"""PIE: real capsule movement, ground damage, attraction, final knockback, wind lifetime."""
import unreal,time,json,traceback,math
from pathlib import Path

class AreaCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase=0;self.deadline=time.monotonic()+65;self.next_press=0;self.started=None;self.target=None;self.stop=False
        self.report={'stages':[],'samples':[],'outward_speed':0,'loop_damage':0,'inward_motor':False,'directional_down':False}
        self.handle=unreal.register_slate_post_tick_callback(self.tick);self.level.editor_request_begin_play()
    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle);self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'SaberAreaPIE.json').write_text(json.dumps(self.report,indent=2))
        print('SABER_AREA_PIE',self.report['status'],self.report.get('error',''))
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
                assert self.combat.get_primary_melee_skill_profile().get_name()=='DA_Saber_Spin'
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    enemy.set_actor_tick_enabled(False);enemy.set_actor_enable_collision(False)
                    ai=enemy.get_controller()
                    if ai:
                        brain=ai.get_component_by_class(unreal.BrainComponent)
                        if brain:brain.stop_logic('Saber area verification')
                self.energy=self.hero.get_component_by_class(unreal.AscendElementComponent)
                unreal.SystemLibrary.execute_console_command(self.world,'ascend.Energy.SpawnOrb 1 0',self.pc);self.phase=1
            elif self.phase==1:
                orb=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnergyOrb)[-1]
                orb.set_editor_property('energy',100);orb.set_actor_location(self.energy.get_absorb_anchor(),False,True)
                self.energy.set_absorbing(True);self.phase=2
            elif self.phase==2:
                if self.hud.get_current_mana()<100:return
                self.energy.set_absorbing(False)
                if not self.combat.request_primary_melee_skill():return
                self.floor_z=self.hero.get_actor_location().z;self.phase=3
            else:
                stage=self.combat.get_primary_melee_skill_stage()
                if not self.report['stages'] or self.report['stages'][-1]!=stage:self.report['stages'].append(stage)
                if stage==2 and self.target is None:
                    p=self.hero.get_actor_location();p.x+=400;p.z=self.floor_z
                    dummies=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendDummyEnemy)
                    if not dummies:
                        unreal.SystemLibrary.execute_console_command(self.world,'summon /Game/Blueprints/AI/BP_Dummy.BP_Dummy_C',self.pc)
                        return
                    self.target=dummies[-1]
                    self.target.set_actor_location(p,False,True)
                    self.target.set_actor_tick_enabled(True);self.target.set_actor_enable_collision(True)
                    self.started=now
                if self.target:
                    p=self.hero.get_actor_location();q=self.target.get_actor_location();dist=math.hypot(q.x-p.x,q.y-p.y)
                    damage=self.target.get_damage_toward_next_orb()+100*self.target.get_dropped_orb_count()
                    if stage==2 and not self.stop:
                        self.report['samples'].append({'distance':dist,'damage':damage,'energy':self.hud.get_current_mana(),'height_difference':p.z-q.z})
                        self.report['loop_damage']=damage
                        if now-self.started>1.5:self.stop=True
                    if stage==3:
                        v=self.target.get_velocity()
                        if dist>1:self.report['outward_speed']=max(self.report['outward_speed'],(v.x*(q.x-p.x)+v.y*(q.y-p.y))/dist)
                    for motor in self.hero.get_components_by_class(unreal.AscendWindMotorComponent):
                        profile=motor.get_editor_property('profile')
                        if motor.get_editor_property('bEnabled') and profile:
                            if profile.get_name()=='DA_Saber_Spin_Inward':self.report['inward_motor']=True
                            if profile.get_name()=='DA_DirectionalWind_Downward':
                                assert stage==3,'Directional window ran outside the authored attack'
                                axis=motor.get_forward_vector()
                                assert axis.z<-.99 and abs(axis.x)<.01 and abs(axis.y)<.01,'Directional wind did not point down'
                                self.report['directional_down']=True
                if not self.stop and now>=self.next_press and 0<=stage<=2:
                    self.pc.fire_light_attack();self.next_press=now+.1
                if stage==-1:
                    assert self.target and self.stop,self.report['stages']
                    assert self.report['loop_damage']>0,'Ground target was not hit by the airborne loop'
                    assert min(s['distance'] for s in self.report['samples'])<300,'Target was not pulled inward'
                    assert self.hud.get_current_mana()<100,'Confirmed hits did not consume energy'
                    assert self.report['outward_speed']>200,'Finisher did not knock the target out'
                    assert self.report['inward_motor'] and self.report['directional_down'],'Wind direction stages missing'
                    for motor in self.hero.get_components_by_class(unreal.AscendWindMotorComponent):
                        profile=motor.get_editor_property('profile')
                        if profile and (profile.get_name().startswith('DA_Saber_Spin_') or profile.get_name()=='DA_DirectionalWind_Downward'):assert not motor.get_editor_property('bEnabled'),'Skill wind survived completion'
                    assert self.hero.get_component_by_class(unreal.AscendCharacterWindComponent).get_active_directional_wind_count()==0,'Directional window survived completion'
                    self.report['status']='passed';self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()

unreal._saber_area_check=AreaCheck()
