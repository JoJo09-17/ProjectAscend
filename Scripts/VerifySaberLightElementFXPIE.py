"""Real light-chain element routing, early/window input, stopping and cancellation."""
import unreal,json,time,traceback
from pathlib import Path

class LightFXCheck:
 def __init__(self):
  self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
  assert not self.level.is_in_play_in_editor()
  self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  self.phase='startup'; self.deadline=time.monotonic()+180
  self.report={'status':'running','cases':[]}; self.case=-1
  self.cases=[('FireEarly',unreal.AscendElement.FIRE,False,False),('FireWindow',unreal.AscendElement.FIRE,True,False),('FireCancel',unreal.AscendElement.FIRE,False,True),('WaterConfigured',unreal.AscendElement.WATER,False,False),('NoneCompatibility',unreal.AscendElement.NONE,False,False)]
  self.handle=unreal.register_slate_post_tick_callback(self.tick)
  self.level.editor_request_begin_play()
 def finish(self,error=None):
  unreal.unregister_slate_post_tick_callback(self.handle)
  self.report.update(status='failed' if error else 'passed',error=error)
  Path(unreal.Paths.project_saved_dir(),'SaberLightElementFXPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf8')
  self.level.editor_request_end_play()
  print('SABER_LIGHT_ELEMENT_FX_PIE',self.report['status'],error)
 def count(self):
  d=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
  return d.get_resolved_event_count() if d else 0
 def next(self):
  self.case+=1
  if self.case==len(self.cases):self.finish();return
  self.combat.cancel_attack()
  self.name,self.next_element,self.window,self.cancel=self.cases[self.case]
  self.anim.montage_stop(0.)
  self.row={'mode':self.name,'montages':[]};self.report['cases'].append(self.row)
  self.initial=self.count();self.index=0;self.pressed=False;self.phase='switch';self.switch_deadline=time.monotonic()+3
 def tick(self,dt):
  try:
   assert time.monotonic()<self.deadline,self.phase
   world=self.editor.get_game_world()
   if not world:return
   if self.phase=='startup':
    pc=unreal.GameplayStatics.get_player_controller(world,0)
    self.hero=pc.get_controlled_pawn() if pc else None
    if not self.hero:return
    pc.disable_input(pc);self.hero.disable_input(pc)
    self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
    self.elements=self.hero.get_component_by_class(unreal.AscendElementComponent)
    self.anim=self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
    p=self.combat.profile;self.stages=list(p.light_attacks[:3])+list(p.light_third_follow_ups)+[p.light_attacks[3]]
    self.expected=sum(sum(isinstance(e.notify,unreal.AscendElementFXNotify) or isinstance(e.notify_state_class,unreal.AscendElementFXWindow) for e in unreal.AnimationLibrary.get_animation_notify_events(a.montage)) for a in self.stages)
    assert self.expected>=20
    for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
     enemy.set_actor_enable_collision(False)
     enemy.set_actor_location(enemy.get_actor_location()+unreal.Vector(100000,100000,0),False,True)
     controller=enemy.get_controller();brain=controller.get_component_by_class(unreal.BrainComponent) if controller else None
     if brain:brain.stop_logic('Element FX QA')
    self.next()
   elif self.phase=='switch':
    if self.elements.get_element()!=self.next_element and not self.elements.set_element(self.next_element):
     assert time.monotonic()<self.switch_deadline,(self.name,str(self.hero.get_current_montage()),str(self.anim.get_editor_property('root_motion_mode')))
     return
    self.phase='begin'
   elif self.phase=='begin':
    assert self.combat.request_attack(False)
    self.phase='chain'
   elif self.phase=='chain':
    active=self.anim.get_current_active_montage();expected=self.stages[self.index].montage
    if active is None and self.pressed and self.index<5:return
    if active!=expected:
     assert self.pressed and self.index<5 and active==self.stages[self.index+1].montage,(self.name,self.index,str(active))
     self.index+=1;self.pressed=False;expected=active
    if not self.row['montages'] or self.row['montages'][-1]!=expected.get_name():self.row['montages'].append(expected.get_name())
    pos=self.anim.montage_get_position(expected)
    if self.cancel and self.index==1 and pos>.2:
     self.combat.cancel_attack();self.phase='settle';self.until=time.monotonic()+5.3;return
    if self.index==5:
     self.phase='stopping';return
    if not self.pressed:
     if self.cancel and self.index==1:return
     if self.window:
      windows=[e for e in unreal.AnimationLibrary.get_animation_notify_events(expected) if isinstance(e.notify_state_class,unreal.AscendMeleeWindow)]
      gate=max(unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e)+unreal.AnimationLibrary.get_anim_notify_event_duration(e) for e in windows)
      if pos<gate+.01:return
     assert self.combat.request_attack(False)
     self.pressed=True
   elif self.phase=='stopping':
    if self.combat.is_attacking():return
    self.until=time.monotonic()+5.3;self.phase='settle'
   elif self.phase=='settle' and time.monotonic()>=self.until:
    d=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
    assert not d or d.get_playback_count()==0,'Leaked element playback'
    assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
    count=self.count()-self.initial;self.row['resolved_events']=count
    if self.cancel:assert 0<count<self.expected,count
    else:assert count==self.expected,(count,self.expected)
    self.row['cleaned_up']=True;self.next()
  except Exception:self.finish(traceback.format_exc())

unreal._saber_light_element_fx_check=LightFXCheck()
