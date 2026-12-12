"""Audition all remaining montage cues with real Fire/Water selection and cancellation.
Direct montage playback isolates cosmetics; combat input routes have separate regressions.
"""
import unreal,json,time,traceback,sys
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
from SaberElementFXConfig import attacks
class RemainingFXCheck:
 def __init__(self):
  self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);assert not self.level.is_in_play_in_editor()
  self.editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  self.phase='startup';self.deadline=time.monotonic()+180;self.case=-1
  self.report={'status':'running','cases':[]};self.handle=unreal.register_slate_post_tick_callback(self.tick)
  self.level.editor_request_begin_play()
 def finish(self,error=None):
  unreal.unregister_slate_post_tick_callback(self.handle)
  self.report.update(status='failed' if error else 'passed',error=error)
  Path(unreal.Paths.project_saved_dir(),'RemainingSaberElementFXPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf8')
  self.level.editor_request_end_play();print('SABER_REMAINING_FX_PIE',self.report['status'],error)
 def count(self):
  d=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
  return d.get_resolved_event_count() if d else 0
 def next(self):
  self.case+=1
  if self.case==len(self.cases):self.finish();return
  self.element,self.action,self.montage=self.cases[self.case]
  events=unreal.AnimationLibrary.get_animation_notify_events(self.montage)
  self.expected=sum(isinstance(e.notify,unreal.AscendElementFXNotify) or isinstance(e.notify_state_class,unreal.AscendElementFXWindow) for e in events)
  assert self.expected>0
  self.row={'element':str(self.element),'action':self.action,'expected':self.expected};self.report['cases'].append(self.row)
  self.combat.cancel_attack();self.anim.montage_stop(0.)
  self.phase='switch';self.until=time.monotonic()+3
 def tick(self,dt):
  try:
   assert time.monotonic()<self.deadline,self.phase
   world=self.editor.get_game_world()
   if not world:return
   if self.phase=='startup':
    pc=unreal.GameplayStatics.get_player_controller(world,0);self.hero=pc.get_controlled_pawn() if pc else None
    if not self.hero:return
    pc.disable_input(pc);self.hero.disable_input(pc)
    self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
    self.elements=self.hero.get_component_by_class(unreal.AscendElementComponent)
    self.anim=self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
    self.cases=[(el,action,m) for el in (unreal.AscendElement.FIRE,unreal.AscendElement.WATER) for action,m in attacks(self.combat.profile)]
    for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
     enemy.set_actor_enable_collision(False)
     enemy.set_actor_location(enemy.get_actor_location()+unreal.Vector(100000,100000,0),False,True)
     controller=enemy.get_controller();brain=controller.get_component_by_class(unreal.BrainComponent) if controller else None
     if brain:brain.stop_logic('Remaining Saber FX QA')
    self.next()
   elif self.phase=='switch':
    if self.elements.get_element()!=self.element and not self.elements.set_element(self.element):
     assert time.monotonic()<self.until,'Element change stayed blocked';return
    self.initial=self.count();assert self.anim.montage_play(self.montage,1.)>0
    if self.action=='Saber.Skill1.Stage03':
     section=self.combat.profile.saber_skill1.rush_loop_section
     self.anim.montage_set_next_section(section,section,self.montage)
    self.started=time.monotonic();self.phase='playing'
   elif self.phase=='playing':
    count=self.count()-self.initial
    assert time.monotonic()-self.started<12,(self.action,count,self.expected)
    # The actual skill loops this short montage; audition several passes too.
    if count>=self.expected and (self.action!='Saber.Skill1.Stage03' or time.monotonic()-self.started>2):
     self.row['resolved']=count
     d=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
     self.row['active_records']=d.get_playback_count()
     assert d.get_playback_count()<=self.expected,('Loop accumulated playback records',self.action)
     self.anim.montage_stop(0.);self.until=time.monotonic()+.15;self.phase='cleanup'
   elif self.phase=='cleanup' and time.monotonic()>=self.until:
    d=self.hero.get_component_by_class(unreal.AscendElementFXComponent)
    assert not d or d.get_playback_count()==0,('Leaked cue after cancel',self.action)
    self.row['cancel_cleaned_up']=True;self.next()
  except Exception:self.finish(traceback.format_exc())
unreal._remaining_saber_fx_qa=RemainingFXCheck()
