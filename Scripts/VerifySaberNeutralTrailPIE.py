"""Exercise unequipped-element ribbon spawning and cancellation in the current map."""
import unreal,time,json,traceback
from pathlib import Path
class NeutralTrailCheck:
    def __init__(self,element=unreal.AscendElement.NONE,system_name='NS_Katana_NeutralTrail',profile_name='DA_SaberFX_None',report_name='SaberNeutralTrailPIE',particle_system_name=None):
        self.element=element;self.system_name=system_name;self.profile_name=profile_name;self.report_name=report_name
        self.particle_system_name=particle_system_name
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase='startup';self.deadline=time.monotonic()+35;self.report={'status':'running'}
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()
    def effects(self):
        return [c for c in unreal.ObjectIterator(unreal.NiagaraComponent) if c.get_owner()==self.hero and c.get_asset() and c.get_asset().get_name()==self.system_name]
    def finish(self,error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        self.report.update(status='failed' if error else 'passed',error=error)
        Path(unreal.Paths.project_saved_dir(),self.report_name+'.json').write_text(json.dumps(self.report,indent=2),encoding='utf8')
        self.level.editor_request_end_play()
        print('NEUTRAL_TRAIL_PIE',self.report)
    def tick(self,dt):
        try:
            now=time.monotonic()
            assert now<self.deadline,self.phase
            world=self.editor.get_game_world()
            if not world:return
            if self.phase=='startup':
                self.hero=unreal.GameplayStatics.get_player_pawn(world,0)
                if not self.hero:return
                self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                if not self.combat:return
                elements=self.hero.get_component_by_class(unreal.AscendElementComponent)
                assert elements.set_element(self.element)
                self.report['element']=str(elements.get_element())
                self.report['combat_profile']=self.combat.get_editor_property('profile').get_path_name()
                for arm in self.hero.get_components_by_class(unreal.SpringArmComponent):
                    arm.set_editor_property('target_arm_length',450.)
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
                    controller=enemy.get_controller()
                    brain=controller.get_component_by_class(unreal.BrainComponent) if controller else None
                    if brain:brain.stop_logic('Neutral trail check')
                    enemy.set_actor_enable_collision(False)
                self.phase='idle';self.until=now+.5
            elif self.phase=='idle' and now>=self.until:
                assert not any(c.is_active() for c in self.effects())
                assert self.combat.request_attack(False)
                self.phase='swing'
            elif self.phase=='swing':
                fx=[c for c in self.effects() if c.is_active()]
                if not fx:return
                self.report['spawned_ribbons']=len(fx)
                self.report['socket']=str(fx[0].get_attach_socket_name())
                allowed={str(t.get_editor_property('socket_name')) for cue in unreal.load_asset('/Game/Combat/FX/Saber/Light/'+self.profile_name).cues.values() for t in cue.weapon_trails}
                assert all(str(c.get_attach_socket_name()) in allowed and c.get_attach_parent() for c in fx)
                self.until=now+.04;self.phase='capture'
            elif self.phase=='capture' and now>=self.until:
                if self.particle_system_name:
                    particles=[c for c in unreal.ObjectIterator(unreal.NiagaraComponent) if c.get_owner()==self.hero and c.get_asset() and c.get_asset().get_name()==self.particle_system_name and c.is_active()]
                    assert particles,'Companion particle system did not spawn'
                    self.report['companion_particles']=len(particles)
                    if self.particle_system_name=='NS_Katana_ThunderParticles019':
                        errors=[]
                        for component in particles:
                            parent=component.get_attach_parent()
                            assert isinstance(parent,unreal.StaticMeshComponent),'Thunder particles are not attached to the weapon'
                            assert str(component.get_attach_socket_name())=='Socket_4'
                            errors.append((component.get_world_location()-parent.get_socket_location('Socket_4')).length())
                        assert max(errors)<.01,errors
                        self.report['particle_socket4_error_cm']=max(errors)
                unreal.AutomationLibrary.take_high_res_screenshot(1280,720,unreal.Paths.project_dir()+'Saved/EnvironmentCombustion/'+self.report_name+'.png')
                self.until=now+.08;self.phase='cancel'
            elif self.phase=='cancel' and now>=self.until:
                self.combat.cancel_attack()
                profile=unreal.load_asset('/Game/Combat/FX/Saber/Light/'+self.profile_name)
                tail=max(t.get_editor_property('tail_lifetime') for cue in profile.cues.values() for t in cue.weapon_trails)
                tail=max([tail]+[b.get_editor_property('max_lifetime') for cue in profile.cues.values() for b in cue.bursts])
                self.until=now+tail+.5;self.phase='cleanup'
            elif self.phase=='cleanup' and now>=self.until:
                assert not any(c.is_active() for c in self.effects()),'Cancellation left ribbon emitting'
                if self.particle_system_name:
                    assert not any(c.get_owner()==self.hero and c.get_asset() and c.get_asset().get_name()==self.particle_system_name and c.is_active() for c in unreal.ObjectIterator(unreal.NiagaraComponent)),'Companion particles survived cleanup limit'
                self.report['cancel_cleaned_up_after_tail']=True
                self.finish()
        except Exception:self.finish(traceback.format_exc())
if __name__=='__main__':unreal._neutral_trail_check=NeutralTrailCheck()
