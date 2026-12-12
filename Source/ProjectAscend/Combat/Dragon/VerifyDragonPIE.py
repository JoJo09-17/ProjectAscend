"""Run a short PIE integration check, capture the corrected dragon, then restore the editor."""
import json
import time
import traceback
from pathlib import Path
import unreal

class DragonPIECheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'Finish the current PIE session first'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.view = unreal.EditorLevelLibrary.get_level_viewport_camera_info()
        self.perf = unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
        self.throttle = self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
        self.stage = 0
        self.next = time.monotonic()+4
        self.report = {}
        self.task = None
        self.capture_path = Path(unreal.Paths.project_saved_dir(),'Screenshots/WindowsEditor/ElementalDragon_Pose.png').resolve()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def close(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        if self.level.is_in_play_in_editor(): self.level.editor_request_end_play()
        self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
        if self.view: unreal.EditorLevelLibrary.set_level_viewport_camera_info(*self.view)
        Path(unreal.Paths.project_saved_dir(),'ElementalDragonPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        unreal.log('DRAGON_PIE_COMPLETE '+json.dumps(self.report))

    def tick(self,dt):
        if time.monotonic()<self.next: return
        self.next=float('inf')
        try:
            if self.stage==0:
                world=self.editor.get_game_world()
                assert world,'No PIE world'
                dragons=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendElementalDragon)
                assert dragons,'No placed dragon in PIE'
                self.dragon=dragons[0]
                self.report['actor_tick_before_freeze']=self.dragon.is_actor_tick_enabled()
                self.report['controller']=str(self.dragon.get_controller())
                self.report['movement_tick']=self.dragon.get_component_by_class(unreal.CharacterMovementComponent).is_component_tick_enabled()
                self.report['world_time']=unreal.GameplayStatics.get_time_seconds(world)
                self.dragon.set_actor_tick_enabled(False)
                self.dragon.cancel_dragon_action()
                self.bar=self.dragon.get_component_by_class(unreal.WidgetComponent)
                widget=self.bar.get_user_widget_object()
                assert isinstance(widget,unreal.AscendAbilitySystemWidget),'World health bar did not initialize'
                rotation=self.dragon.get_actor_rotation()
                mesh=self.dragon.get_component_by_class(unreal.SkeletalMeshComponent)
                mr=mesh.get_editor_property('relative_rotation')
                assert abs(rotation.pitch)<.01 and abs(rotation.roll)<.01
                assert abs(mr.pitch)<.01 and abs(mr.yaw+90)<.01 and abs(mr.roll)<.01
                assert widget.get_current_health()==900 and widget.get_max_health()==900
                self.report.update(health=widget.get_current_health(),max_health=widget.get_max_health(),widget_class=widget.get_class().get_name(),bar_visible=self.bar.is_visible(),actor_rotation=str(rotation),mesh_rotation=str(mr))
                pc=unreal.GameplayStatics.get_player_controller(world,0)
                location=self.dragon.get_actor_location()
                camera_location=location+unreal.Vector(650,-700,340)
                camera_rotation=unreal.MathLibrary.find_look_at_rotation(camera_location,location+unreal.Vector(0,0,25))
                pawn=pc.get_controlled_pawn()
                movement=pawn.get_component_by_class(unreal.CharacterMovementComponent)
                if movement: movement.disable_movement()
                camera=pawn.get_component_by_class(unreal.CameraComponent)
                camera.set_editor_property('absolute_location',True)
                camera.set_editor_property('absolute_rotation',True)
                camera.set_editor_property('relative_location',camera_location)
                camera.set_editor_property('relative_rotation',camera_rotation)
                pc.set_view_target_with_blend(pawn,0.)
                self.pc=pc
                self.world=world
                self.widget=widget
                self.stage=1
                self.next=time.monotonic()+4
            elif self.stage==1:
                mesh=self.dragon.get_component_by_class(unreal.SkeletalMeshComponent)
                self.report['location']=str(self.dragon.get_actor_location())
                self.report['mesh_transform']=str(mesh.get_world_transform())
                self.report['animation']=str(mesh.get_anim_instance())
                self.report['bones']={b:str(mesh.get_socket_location(b)) for b in ['root','pelvis','head','l-foot','r-foot','l-hand','r-hand']}
                self.report['state']=str(self.dragon.get_editor_property('dragon_state'))
                movement=self.dragon.get_component_by_class(unreal.CharacterMovementComponent)
                self.report['floor']=str(movement.get_editor_property('current_floor'))
                self.report['movement_mode']=str(movement.get_editor_property('movement_mode'))
                assert movement.get_editor_property('movement_mode')==unreal.MovementMode.MOVE_WALKING, 'Dragon did not settle onto the floor'
                floor=movement.get_editor_property('current_floor')
                assert floor.get_editor_property('walkable_floor'), 'No walkable floor below the capsule'
                capsule=self.dragon.get_component_by_class(unreal.CapsuleComponent)
                self.report['capsule_half_height']=capsule.get_scaled_capsule_half_height()
                self.capture_timestamp=time.time()
                unreal.SystemLibrary.execute_console_command(self.world,'Shot filename="'+str(self.capture_path)+'" -nosuffix',self.pc)
                self.capture_start=time.monotonic()
                self.stage=2
                self.next=time.monotonic()+2
            else:
                if not self.capture_path.exists() or self.capture_path.stat().st_mtime < self.capture_timestamp:
                    assert time.monotonic()-self.capture_start<40,'Screenshot timeout'
                    self.next=time.monotonic()+1
                    return
                self.report['status']='passed'
                self.report['screenshot']=str(self.capture_path)
                self.close()
        except Exception:
            self.report['status']='failed'
            self.report['error']=traceback.format_exc()
            self.close()

unreal._dragon_pie_check=DragonPIECheck()
