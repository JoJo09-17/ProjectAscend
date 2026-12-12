"""Verify real flight transforms, repeated GAS damage and continuous feedback in PIE.

Two temporary training targets follow the blade during the contact phase to
exercise sustained overlap deterministically. They are moved away to test misses.
Only PIE copies are changed; all are discarded when the session ends.
"""
import json
import time
import traceback
from pathlib import Path
import unreal

class FlyingBladeCheck:
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.phase='startup'; self.deadline=time.monotonic()+120
        self.report={'status':'running','samples':[],'flights':{}}
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def finish(self,error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.report.update(status='failed' if error else 'passed',error=error)
        Path(unreal.Paths.project_saved_dir(),'SaberFlyingBladePIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        print('SABER_FLYING_BLADE_PIE',self.report['status'],error)

    def tick(self,dt):
        try:
            assert time.monotonic()<self.deadline,self.phase
            world=self.editor.get_game_world()
            if not world:return
            if self.phase=='startup':
                self.pc=unreal.GameplayStatics.get_player_controller(world,0)
                self.hero=self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:return
                self.pc.disable_input(self.pc)
                self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                self.feedback=self.hero.get_component_by_class(unreal.AscendCombatFeedbackComponent)
                self.mesh=self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
                self.anim=self.mesh.get_anim_instance()
                self.profile=self.combat.profile
                prepared=json.loads(Path(unreal.Paths.project_saved_dir(),'SaberLightFourthHeavyPrepared.json').read_text())
                self.flight_sequences={r['stage']:unreal.load_asset(r['sequence']) for r in prepared if r['profile']==self.profile.get_path_name().split('.')[0]}
                assert len(self.profile.light_fourth_heavy_follow_ups)==4
                self.stages=list(self.profile.light_attacks[:3])+list(self.profile.light_third_follow_ups)+[self.profile.light_attacks[3]]+list(self.profile.light_fourth_heavy_follow_ups)
                self.report['profile']=self.profile.get_path_name()
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
                    controller=enemy.get_controller()
                    brain=controller.get_component_by_class(unreal.BrainComponent) if controller else None
                    if brain:brain.stop_logic('Flying blade QA')
                    enemy.set_actor_enable_collision(False)
                    enemy.set_actor_location(enemy.get_actor_location()+unreal.Vector(100000,100000,0),False,True)
                self.before={d.get_path_name() for d in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendDummyEnemy)}
                for _ in range(2):
                    unreal.SystemLibrary.execute_console_command(world,'summon /Game/Blueprints/AI/BP_Dummy.BP_Dummy_C',self.pc)
                    for d in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendDummyEnemy):
                        if d.get_path_name() not in self.before:
                            d.set_actor_location(d.get_actor_location()+unreal.Vector(10000,10000,0),False,True)
                self.phase='targets'
            elif self.phase=='targets':
                self.targets=[d for d in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendDummyEnemy) if d.get_path_name() not in self.before]
                if len(self.targets)!=2:return
                self.widgets=[d.get_component_by_class(unreal.WidgetComponent).get_user_widget_object() for d in self.targets]
                if not all(isinstance(w,unreal.AscendAbilitySystemWidget) for w in self.widgets):return
                for d in self.targets:
                    d.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
                    capsule=d.get_component_by_class(unreal.CapsuleComponent)
                    capsule.set_capsule_size(100.,130.,True)
                    capsule.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
                    capsule.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN,unreal.CollisionResponseType.ECR_IGNORE)
                    d.set_actor_location(self.hero.get_actor_location()+unreal.Vector(10000,10000,0),False,True)
                self.report['health_before']=[w.get_current_health() for w in self.widgets]
                self.combat.cancel_attack()
                self.index=0; self.pressed=False; self.old_handle=0
                self.phase='start'
            elif self.phase=='start':
                if not self.combat.request_attack(False):return
                self.phase='chain'
            elif self.phase=='chain':
                active=self.anim.get_current_active_montage()
                expected=self.stages[self.index].montage
                if active is None and self.pressed and self.index<5:return
                if active!=expected:
                    assert self.pressed and self.index<9 and active==self.stages[self.index+1].montage,(self.index,str(active))
                    self.index+=1; self.pressed=False
                    expected=active
                position=self.anim.montage_get_position(expected)
                flying=self.combat.is_blade_in_flight()
                sustained=self.feedback.is_sustained_contact_active()
                handle=self.feedback.get_sustained_rumble_handle()
                if sustained and self.old_handle:
                    assert handle==self.old_handle,'Continuous contact restarted the rumble handle'
                self.old_handle=handle if sustained else 0
                if self.index in (6,7,8):
                    key=str(self.index-5)
                    stats=self.report['flights'].setdefault(key,{'max_separation':0,'feedback_frames':0,'start_ticks':self.combat.get_flying_blade_damage_tick_count()})
                    distance=(self.combat.get_flying_blade_location()-self.mesh.get_socket_location('hand_r')).length()
                    stats['max_separation']=max(stats['max_separation'],distance)
                    stats['feedback_frames']+=int(sustained)
                    stats['end_ticks']=self.combat.get_flying_blade_damage_tick_count()
                    if sustained and hasattr(self,'last_target_positions'):
                        for target,last in zip(self.targets,self.last_target_positions):
                            outward=last-self.hero.get_actor_location()
                            delta=target.get_actor_location()-last
                            step=(delta.x*outward.x+delta.y*outward.y)/max(.001,(outward.x*outward.x+outward.y*outward.y)**.5)
                            stats['max_outward_step_cm']=max(stats.get('max_outward_step_cm',0),step)
                    if self.index==6 and position>.5 and not getattr(self,'captured_flight',False):
                        unreal.SystemLibrary.execute_console_command(world,'HighResShot 1280x720',self.pc)
                        self.captured_flight=True
                    flight=self.stages[self.index].flying_blade
                    if flying and flight.release_time+.12<position<flight.catch_time-.08:
                        # Compare the live hand-attached mesh against the baked
                        # trajectory reconstructed in character root space. This
                        # catches wrong skeleton axes and runtime pose overrides.
                        seq=self.flight_sequences[self.index-5]
                        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,position,unreal.AnimPoseEvaluationOptions())
                        root=unreal.AnimPoseExtensions.get_bone_pose(pose,'root',unreal.AnimPoseSpaces.WORLD)
                        hand=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD)
                        relative=unreal.MathLibrary.make_relative_transform(hand,root)
                        sample=flight.grip_relative_samples[round(position*flight.sample_rate)]
                        compose=unreal.MathLibrary.compose_transforms
                        weapon=compose(compose(compose(self.profile.weapon_attachments[0].offset,sample),relative),self.mesh.get_socket_transform('root'))
                        # Weapon origin, obtained from the same runtime hand transform.
                        live=compose(compose(self.profile.weapon_attachments[0].offset,sample),self.mesh.get_socket_transform('hand_r'))
                        error=(live.translation-weapon.translation).length()
                        stats['max_live_root_trajectory_error_cm']=max(stats.get('max_live_root_trajectory_error_cm',0),error)
                        assert error<1,('Live flight deviated from baked root trajectory',key,position,error)
                    # Stage 2 deliberately misses: a flying blade alone must never rumble.
                    if self.index==7:
                        assert not sustained,'Whiff started feedback'
                    if flying and self.index!=7:
                        for offset,target in enumerate(self.targets):
                            target.set_actor_location(self.combat.get_flying_blade_location()+unreal.Vector(0,offset*15,0),False,True)
                    else:
                        for target in self.targets:target.set_actor_location(self.hero.get_actor_location()+unreal.Vector(10000,10000,0),False,True)
                    self.last_target_positions=[t.get_actor_location() for t in self.targets]
                    self.report['samples'].append({'stage':key,'time':position,'flying':flying,'separation':distance,
                        'damage_ticks':self.combat.get_flying_blade_damage_tick_count(),'feedback':sustained,'handle':handle,
                        'health':[w.get_current_health() for w in self.widgets]})
                    if self.index==8 and stats['feedback_frames']>=8 and stats['end_ticks']-stats['start_ticks']>=4:
                        self.combat.cancel_attack()
                        assert not self.combat.is_blade_in_flight() and not self.feedback.is_sustained_contact_active()
                        assert self.feedback.get_sustained_rumble_handle()==0
                        self.report['cancel_stops_feedback_and_flight']=True
                        self.cancel_health=[w.get_current_health() for w in self.widgets]
                        self.until=time.monotonic()+.4; self.phase='cancelled'
                        return
                else:
                    assert not sustained
                if not self.pressed and self.index<9:
                    assert self.combat.request_attack(self.index+1>=6)
                    self.pressed=True
            elif self.phase=='cancelled' and time.monotonic()>=self.until:
                assert self.cancel_health==[w.get_current_health() for w in self.widgets],'Damage continued after cancel'
                assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
                assert not self.feedback.is_sustained_contact_active()
                assert len(self.report['flights'])==3
                for key,stats in self.report['flights'].items():
                    assert stats['max_separation']>200,stats
                    if key=='2':
                        assert stats['end_ticks']==stats['start_ticks'] and stats['feedback_frames']==0
                    else:
                        assert stats['end_ticks']-stats['start_ticks']>=4 and stats['feedback_frames']>=8,stats
                        assert stats.get('max_outward_step_cm',0)>.1,('No outward movement during damaging contact',stats)
                after=[w.get_current_health() for w in self.widgets]
                assert all(a<b for a,b in zip(after,self.report['health_before']))
                self.report['health_after']=after
                self.report['no_damage_after_cancel']=True
                self.finish()
        except Exception:self.finish(traceback.format_exc())

unreal._saber_flying_blade_check=FlyingBladeCheck()
