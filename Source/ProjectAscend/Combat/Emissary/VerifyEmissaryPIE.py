"""Stage temporary actors, observe native combat in PIE, then remove them and restore the map."""
import unreal,time,json,traceback
from pathlib import Path

class EmissaryCheck:
    names=['Wind','Thunder','Water','Fire','Earth']
    expected=[3,3,1,2,1]
    def __init__(self):
        self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(),'An existing PIE session is active'
        self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.original=self.editor.get_editor_world().get_path_name().split('.')[0]
        assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
        if self.original!='/Game/Maps/DevelopmentMap':assert self.level.load_level('/Game/Maps/DevelopmentMap')
        self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.staged=[];self.report={'variants':{}};self.stage=0;self.index=0;self.seen={};self.start=time.monotonic();self.next=self.start+.5
        for i,name in enumerate(self.names):
            cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/AI/Emissaries/BP_Emissary_'+name)
            point=unreal.Vector(1250,1550+i*300,450)
            ignored=[a for a in self.actors.get_all_level_actors() if isinstance(a,unreal.Pawn)]
            hit=unreal.SystemLibrary.line_trace_single(self.editor.get_editor_world(),point,point-unreal.Vector(0,0,1000),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignored,unreal.DrawDebugTrace.NONE,True).to_tuple()
            assert hit[0] and hit[7].z>.7,'No floor for test actor'
            point.z=hit[5].z+102
            actor=self.actors.spawn_actor_from_class(cls,point,unreal.Rotator(pitch=0,yaw=0,roll=0))
            actor.set_actor_label('Emissary_QA_'+name);actor.set_actor_tick_enabled(False);self.staged.append(actor)
        self.handle=unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def finish(self,error=None):
        self.report['status']='failed' if error else 'passed'
        if error:self.report['error']=error
        self.level.editor_request_end_play();self.stage=99;self.next=time.monotonic()+1

    def cleanup(self):
        if self.level.is_in_play_in_editor():return
        for actor in self.staged:
            if unreal.SystemLibrary.is_valid(actor):self.actors.destroy_actor(actor)
        assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
        if self.original!='/Game/Maps/DevelopmentMap':self.level.load_level(self.original)
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        unreal.unregister_slate_post_tick_callback(self.handle)
        Path(unreal.Paths.project_saved_dir(),'EmissaryPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        print('EMISSARY_PIE_COMPLETE',self.report)

    def begin_variant(self):
        self.enemy=self.enemies[self.index]
        for other in self.enemies:
            if unreal.SystemLibrary.is_valid(other):
                other.set_actor_tick_enabled(False);other.set_actor_enable_collision(other==self.enemy);other.set_actor_hidden_in_game(other!=self.enemy)
        p=self.enemy.get_actor_location()
        self.pawn.set_actor_location(p+unreal.Vector(780,0,0),False,True)
        self.pawn.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
        self.enemy.set_actor_rotation(unreal.Rotator(pitch=0,yaw=0,roll=0),False)
        self.enemy.set_actor_tick_enabled(True)
        self.variant_start=time.monotonic();self.seen={}
        self.entry={'states':[],'shots':0,
                    'element':str(self.enemy.get_component_by_class(unreal.AscendElementComponent).get_element())}
        self.report['variants'][self.names[self.index]]=self.entry
        self.captured=False;self.stage=2

    def tick(self,dt):
        if time.monotonic()<self.next:return
        self.next=time.monotonic()+.035
        try:
            if self.stage==99:self.cleanup();return
            if time.monotonic()-self.start>120:raise AssertionError('PIE timeout')
            if self.stage==0:
                self.world=self.editor.get_game_world()
                if not self.world:return
                self.pc=unreal.GameplayStatics.get_player_controller(self.world,0)
                self.pawn=self.pc.get_controlled_pawn() if self.pc else None
                if not self.pawn:return
                all_actors=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendElementalEmissary)
                self.enemies=[next(a for a in all_actors if a.get_actor_label()=='Emissary_QA_'+n) for n in self.names]
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendEnemyCharacter):
                    enemy.set_actor_tick_enabled(False)
                    if enemy not in self.enemies:enemy.set_actor_enable_collision(False);enemy.set_actor_hidden_in_game(True)
                    if enemy not in self.enemies and enemy.get_controller():enemy.get_controller().set_actor_tick_enabled(False)
                self.camera=self.pawn.get_component_by_class(unreal.CameraComponent)
                self.pc.set_view_target_with_blend(self.pawn,0.)
                self.camera.set_editor_property('absolute_location',True);self.camera.set_editor_property('absolute_rotation',True)
                center=self.enemies[2].get_actor_location()+unreal.Vector(0,0,30)
                eye=center+unreal.Vector(1000,-200,650)
                self.camera.set_editor_property('relative_location',eye)
                self.camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(eye,center))
                self.stage=1;self.next=time.monotonic()+1
                return
            if self.stage==1:
                unreal.SystemLibrary.execute_console_command(self.world,'Shot filename=Emissary_FiveElements.png -nosuffix',self.pc)
                self.stage=10;self.next=time.monotonic()+.3;return
            if self.stage==10:self.begin_variant();return
            if self.stage==3:
                if time.monotonic()<self.death_until:return
                assert not self.enemy.get_component_by_class(unreal.SkeletalMeshComponent).is_simulating_physics()
                self.enemy.set_actor_hidden_in_game(True)
                self.index+=1
                if self.index==len(self.names):self.finish();return
                self.begin_variant();return
            state=str(self.enemy.state).split(':')[0].split('.')[-1]
            if time.monotonic()-self.variant_start>.2 and 'health' not in self.entry:
                widget=self.enemy.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
                self.entry['health']=widget.get_current_health()
                assert self.entry['health']==[320.,320.,350.,320.,420.][self.index],'Health bar lost binding after visibility restoration'
            if not self.entry['states'] or self.entry['states'][-1]!=state:self.entry['states'].append(state)
            p=self.enemy.get_actor_location();eye=p+unreal.Vector(600,-650,450)
            self.camera.set_editor_property('relative_location',eye)
            self.camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(eye,p+unreal.Vector(170,0,50)))
            balls=[b for b in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendRangedProjectile) if b.get_owner()==self.enemy]
            for ball in balls:
                key=ball.get_path_name()
                if key not in self.seen:self.seen[key]=time.monotonic();self.entry['shots']+=1
                # Keep this visual check deterministic and non-lethal; native tests cover GAS damage.
                if time.monotonic()-self.seen[key]>.28:ball.destroy_actor()
            if balls and not self.captured:
                self.captured=True
                unreal.SystemLibrary.execute_console_command(self.world,'Shot filename=Emissary_'+self.names[self.index]+'_Spell.png -nosuffix',self.pc)
            if self.entry['shots']>=self.expected[self.index] and state=='RECOVER':
                assert {'SPELL_WINDUP','SPELL_CAST'}<=set(self.entry['states']),self.entry
                self.enemy.die();self.entry['death_state']=str(self.enemy.state)
                assert self.enemy.state==unreal.AscendEmissaryState.DEAD
                assert not self.enemy.get_component_by_class(unreal.WidgetComponent).is_visible()
                self.stage=3;self.death_until=time.monotonic()+4.1
            elif time.monotonic()-self.variant_start>16:raise AssertionError('Variant did not complete spell: '+str(self.entry))
        except Exception:
            if self.stage==99:
                unreal.unregister_slate_post_tick_callback(self.handle);self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
                self.report['cleanup_error']=traceback.format_exc();Path(unreal.Paths.project_saved_dir(),'EmissaryPIE.json').write_text(json.dumps(self.report,indent=2));print(self.report)
            else:self.finish(traceback.format_exc())

unreal._emissary_check=EmissaryCheck()


