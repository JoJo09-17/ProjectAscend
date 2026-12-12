"""Observe real Notify-driven roar + takeoff rain; no debug release functions."""
import unreal,time,json,traceback
from pathlib import Path

class ElementCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.report={'states':[],'peak_meteors':0,'stagger_seen':False,'warning_seen':False,'falling_seen':False}
        self.started=False; self.next=time.monotonic()+.3; self.deadline=time.monotonic()+50
        self.sampled=False; self.repositioned=False; self.last_count=0; self.first_meteor=None
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        Path(unreal.Paths.project_saved_dir(),'DragonElementsPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        print('DRAGON_ELEMENTS_PIE',self.report)

    def tick(self,dt):
        if time.monotonic()<self.next:return
        self.next=time.monotonic()+.05
        try:
            if time.monotonic()>self.deadline: raise AssertionError('Timed out: '+str(self.report))
            if not self.started:
                self.world=self.editor.get_game_world()
                if not self.world:return
                dragons=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendElementalDragon)
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                if not dragons or not self.pc or not self.pc.get_controlled_pawn():return
                self.dragon=dragons[0]; self.pawn=self.pc.get_controlled_pawn()
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    if enemy!=self.dragon:
                        enemy.set_actor_tick_enabled(False)
                        if enemy.get_controller():enemy.get_controller().set_actor_tick_enabled(False)
                self.origin=self.dragon.get_actor_location()
                self.pawn.set_actor_location(self.origin+unreal.Vector(600,0,0),False,True)
                self.dragon.set_actor_rotation(unreal.Rotator(pitch=0,yaw=0,roll=0),False)
                self.camera=self.pawn.get_component_by_class(unreal.CameraComponent)
                self.camera.set_editor_property('absolute_location',True);self.camera.set_editor_property('absolute_rotation',True)
                self.feedback=self.pawn.get_component_by_class(unreal.AscendCombatFeedbackComponent)
                self.feedback_before=self.feedback.get_played_impulse_count()
                self.report['profile']=self.dragon.dragon_profile.get_path_name()
                self.report['element']=str(self.dragon.get_component_by_class(unreal.AscendElementComponent).get_element())
                self.report['health_bar']=self.dragon.get_component_by_class(unreal.WidgetComponent).get_user_widget_object().get_current_health()
                self.start=time.monotonic();self.started=True
            elapsed=time.monotonic()-self.start
            state=str(self.dragon.dragon_state).split(':')[0].split('.')[-1]
            if not self.report['states'] or self.report['states'][-1]!=state:self.report['states'].append(state)
            self.report['stagger_seen']|=self.pawn.is_staggered()
            if self.report['stagger_seen'] and elapsed>2 and not self.repositioned:
                self.pawn.set_actor_location(self.origin+unreal.Vector(950,0,0),False,True)
                self.pawn.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
                self.repositioned=True
                self.report['roar_feedback_delta']=self.feedback.get_played_impulse_count()-self.feedback_before
            hazards=[h for h in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendDragonHazard) if h.skill and h.skill.pattern==unreal.AscendDragonSkillPattern.METEOR_RAIN]
            count=len(hazards);self.report['peak_meteors']=max(count,self.report['peak_meteors'])
            assert count<=8,'Global meteor cap exceeded'
            for hazard in hazards:
                ball=next(c for c in hazard.get_components_by_class(unreal.StaticMeshComponent) if c.get_name()=='Ball')
                self.report['warning_seen']|=not ball.is_visible()
                self.report['falling_seen']|=ball.is_visible()
            eye=self.origin+unreal.Vector(1600,-1800,1400)
            self.camera.set_editor_property('relative_location',eye)
            self.camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(eye,self.origin+unreal.Vector(550,0,350)))
            if count and self.first_meteor is None:self.first_meteor=time.monotonic()
            if count>=3 and self.report['falling_seen'] and not self.sampled:
                self.sampled=True
                unreal.SystemLibrary.execute_console_command(self.world,'Shot filename=Dragon_Fire_Meteors.png -nosuffix',self.pc)
            if self.first_meteor and time.monotonic()-self.first_meteor>10:
                assert self.report['stagger_seen'] and self.report.get('roar_feedback_delta',0)>0
                assert self.report['warning_seen'] and self.report['falling_seen']
                assert 'TAKING_OFF' in self.report['states']
                self.report['stagger_recovered']=not self.pawn.is_staggered()
                self.report['status']='passed'; self.close()
        except Exception:
            self.report['status']='failed';self.report['error']=traceback.format_exc();self.close()

unreal._dragon_element_check=ElementCheck()

