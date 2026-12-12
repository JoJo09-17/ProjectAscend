"""Real six-press route, each late-light stop with/without live movement input."""
import unreal,json,time,traceback
from pathlib import Path
class RecoveryCheck:
 def __init__(self):
  self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);assert not self.level.is_in_play_in_editor()
  self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  self.phase='startup';self.deadline=time.monotonic()+150;self.case=-1
  self.cases=[(i,move) for i in (2,3,4,5) for move in (False,True)]+[(5,'keyboard'),(5,'gamepad'),(5,'dodge')]
  self.report={'status':'running','cases':[]}
  self.handle=unreal.register_slate_post_tick_callback(self.tick);self.level.editor_request_begin_play()
 def finish(self,error=None):
  unreal.unregister_slate_post_tick_callback(self.handle)
  self.report.update(status='failed' if error else 'passed',error=error)
  Path(unreal.Paths.project_saved_dir(),'HellGirlLightRecoveryPIE.json').write_text(json.dumps(self.report,indent=2))
  self.level.editor_request_end_play();print('HELLGIRL_RECOVERY_PIE',self.report['status'],error)
 def next(self):
  if hasattr(self,'input_action') and self.input_action:
   self.inputs.inject_input_vector_for_action(self.input_action,unreal.Vector(),[],[])
  self.input_action=None
  self.case+=1
  if self.case==len(self.cases):self.finish();return
  self.combat.cancel_attack();self.anim.montage_stop(0.)
  self.hero.set_actor_location(self.spawn_location,False,True)
  self.movement.stop_movement_immediately()
  self.target,self.move=self.cases[self.case];self.index=0;self.pressed=False
  if isinstance(self.move,str):
   self.pc.enable_input(self.pc);self.hero.enable_input(self.pc)
   self.input_action=unreal.load_asset('/Game/Input/Actions/'+('IA_Move' if self.move=='keyboard' else 'IA_GamepadMove'))
  self.row=dict(stage=self.target,move=self.move);self.report['cases'].append(self.row)
  self.phase='start';self.until=time.monotonic()+.4
 def move_input(self):
  if self.input_action:self.inputs.inject_input_vector_for_action(self.input_action,unreal.Vector(1,0,0),[],[])
  else:self.hero.add_movement_input(unreal.Vector(0,1,0),1.,True)
 def tick(self,dt):
  try:
   assert time.monotonic()<self.deadline,self.phase
   world=self.editor.get_game_world()
   if not world:return
   if self.phase=='startup':
    pc=unreal.GameplayStatics.get_player_controller(world,0);self.hero=pc.get_controlled_pawn() if pc else None
    if not self.hero:return
    self.pc=pc
    subsystems=[s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if isinstance(s.get_outer(),unreal.LocalPlayer)]
    assert len(subsystems)==1,subsystems
    self.inputs=subsystems[0]
    pc.disable_input(pc);self.hero.disable_input(pc)
    self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
    self.anim=self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
    self.movement=self.hero.get_component_by_class(unreal.CharacterMovementComponent)
    self.spawn_location=self.hero.get_actor_location()
    p=self.combat.profile;assert p.get_name()=='DA_Saber_HellGirl'
    self.stages=list(p.light_attacks[:3])+list(p.light_third_follow_ups)+[p.light_attacks[3]]
    for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
     enemy.set_actor_enable_collision(False)
     ai=enemy.get_controller();brain=ai.get_component_by_class(unreal.BrainComponent) if ai else None
     if brain:brain.stop_logic('HellGirl recovery QA')
    self.next()
   elif self.phase=='start':
    if time.monotonic()<self.until:return
    if self.combat.request_attack(False):self.phase='chain'
   elif self.phase=='chain':
    current=self.anim.get_current_active_montage()
    if current!=self.stages[self.index].montage:
     assert self.pressed and current==self.stages[self.index+1].montage,('Chain interrupted',self.index,str(current))
     self.index+=1;self.pressed=False
    if self.index==self.target:
     self.started=time.monotonic();self.last_position=self.anim.montage_get_position(current)
     self.row['entry_position']=self.last_position;self.phase='recovery'
    elif not self.pressed:
     assert self.combat.request_attack(False);self.pressed=True
   elif self.phase=='recovery':
    attack=self.stages[self.target];m=attack.montage
    if self.move=='dodge':
     self.move_input()
     self.inputs.inject_input_vector_for_action(unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge'),unreal.Vector(1,0,0),[],[])
     self.until=time.monotonic()+.2;self.phase='dodge';self.row['max_move_speed']=0.;return
    if self.combat.is_attacking():
     self.last_position=max(self.last_position,self.anim.montage_get_position(m))
     if self.move:self.move_input()
     assert time.monotonic()-self.started<4,'Did not finish recovery'
    else:
     self.row['last_active_position']=self.last_position
     self.row['recovery_elapsed']=time.monotonic()-self.started
     assert not self.combat.is_damage_window_open()
     if self.move:
      assert self.last_position>=attack.movement_recovery_time-.045,('Recovered before window',self.row)
      assert self.last_position<m.get_play_length()-.01,('Waited for full montage',self.row)
     else:assert self.row['recovery_elapsed']>=(m.get_play_length()-self.row['entry_position'])/attack.play_rate-.04,('Idle recovery was truncated',self.row)
     self.until=time.monotonic()+.25;self.phase='settle';self.row['max_move_speed']=0.
   elif self.phase=='settle':
    self.row['max_move_speed']=max(self.row['max_move_speed'],self.hero.get_velocity().length())
    if self.move:self.move_input()
    if time.monotonic()<self.until:return
    if self.move:assert self.row['max_move_speed']>5,('Movement stayed blocked after recovery',str(self.hero.get_actor_location()))
    fx=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
    assert not fx or fx.get_playback_count()==0,'FX records survived recovery'
    assert not self.combat.is_attacking(),'A stale input restarted attack'
    self.row['cleaned_up']=True;self.next()
   elif self.phase=='dodge':
    self.row['max_move_speed']=max(self.row['max_move_speed'],self.hero.get_velocity().length())
    if time.monotonic()<self.until:return
    assert not self.combat.is_attacking() and not self.combat.is_damage_window_open(),'Dodge failed to cancel the swing'
    assert self.row['max_move_speed']>5,'Dodge produced no movement'
    self.row['cancel_cleaned_up']=True;self.next()
  except Exception:self.finish(traceback.format_exc())
unreal._hellgirl_recovery_check=RecoveryCheck()
