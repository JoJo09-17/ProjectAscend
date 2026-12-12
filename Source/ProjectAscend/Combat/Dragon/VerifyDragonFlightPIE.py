"""Observe one complete autonomous flight cycle in PIE, then restore the editor."""
import unreal,time,json,traceback
from pathlib import Path

class FlightCheck:
    def __init__(self,verify_death=False):
        self.verify_death=verify_death
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(),'A PIE session is already active'
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.next=time.monotonic()+3
        self.stage=0
        self.report={'states':[]}
        self.sampled=False
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'DragonFlightDeathPIE.json' if self.verify_death else 'DragonFlightPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        unreal.log('DRAGON_FLIGHT_PIE '+json.dumps(self.report))

    def tick(self,dt):
        if time.monotonic()<self.next:return
        self.next=time.monotonic()+.1
        try:
            if self.stage==0:
                self.world=self.editor.get_game_world()
                self.dragon=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendElementalDragon)[0]
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                pawn=self.pc.get_controlled_pawn()
                for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    if a!=self.dragon:
                        a.set_actor_tick_enabled(False)
                        c=a.get_controller()
                        if c: c.set_actor_tick_enabled(False)
                p=self.dragon.get_actor_location()
                pawn.set_actor_location(p+unreal.Vector(950,0,0),False,True)
                pawn.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
                self.dragon.set_actor_rotation(unreal.Rotator(pitch=0,yaw=0,roll=0),False)
                self.camera=pawn.get_component_by_class(unreal.CameraComponent)
                self.camera.set_editor_property('absolute_location',True)
                self.camera.set_editor_property('absolute_rotation',True)
                self.origin=p
                self.start=time.monotonic()
                self.stage=1
            state=str(self.dragon.get_editor_property('dragon_state')).split(':')[0].split('.')[-1]
            if not self.report['states'] or self.report['states'][-1]['state']!=state:
                self.report['states'].append({'state':state,'time':round(time.monotonic()-self.start,2),'z':self.dragon.get_actor_location().z})
            p=self.dragon.get_actor_location()
            eye=self.origin+unreal.Vector(850,-950,600)
            self.camera.set_editor_property('relative_location',eye)
            self.camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(eye,p))
            if state in ['FLYING','AIR_ATTACK'] and p.z-self.origin.z>180 and not self.sampled:
                self.sampled=True
                self.report['flight_height']=p.z-self.origin.z
                self.report['movement_mode']=str(self.dragon.get_component_by_class(unreal.CharacterMovementComponent).get_editor_property('movement_mode'))
                self.report['hit_material']=self.dragon.get_editor_property('dragon_profile').get_editor_property('hit_reaction_material').get_path_name()
                self.report['material_handle']=self.dragon.play_hit_reaction_material()
                self.report['health']=self.dragon.get_component_by_class(unreal.WidgetComponent).get_user_widget_object().get_current_health()
                unreal.SystemLibrary.execute_console_command(self.world,'Shot filename=ElementalDragon_Flight.png -nosuffix',self.pc)
                if self.verify_death: self.dragon.die()
            elapsed=time.monotonic()-self.start
            seen={s['state'] for s in self.report['states']}
            if self.verify_death and 'DYING_AIR' in seen and state=='DEAD' and not self.dragon.get_editor_property('airborne'):
                self.report['grounded_death_z']=p.z
                assert abs(p.z-self.origin.z)<30,'Corpse did not reach the original ground height'
                self.report['status']='passed'
                self.close()
            elif not self.verify_death and elapsed>16 and 'LANDING' in seen and not self.dragon.get_editor_property('airborne'):
                assert {'TAKING_OFF','FLYING','AIR_ATTACK','LANDING'}<=seen,seen
                assert self.report.get('material_handle',0)>0
                self.report['status']='passed'
                self.close()
            elif elapsed>40:
                raise AssertionError('Flight cycle timeout: '+str(seen))
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()

unreal._dragon_flight_check=FlightCheck()
