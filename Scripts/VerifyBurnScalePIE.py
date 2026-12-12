import unreal,time,json,traceback
from pathlib import Path
class SkyCityFireVerification:
 def __init__(self):
  self.ed=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
  assert not self.level.is_in_play_in_editor()
  self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
  self.throttle=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
  self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
  self.started=time.monotonic();self.phase='startup';self.tracing=False;self.report={'attacks':[]}
  self.handle=unreal.register_slate_post_tick_callback(self.tick)
  self.level.editor_request_begin_play()
 def finish(self,error=None):
  unreal.unregister_slate_post_tick_callback(self.handle)
  if self.tracing:unreal.SystemLibrary.execute_console_command(self.world,'Trace.Stop')
  if hasattr(self,'controller') and unreal.SystemLibrary.is_valid(self.controller):self.controller.enable_input(self.controller)
  self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.throttle)
  self.report['error']=error
  Path(unreal.Paths.project_saved_dir(),'Profiling/FireTrace/burn_scale_playback.json').write_text(json.dumps(self.report,indent=2))
  self.level.editor_request_end_play()
  print('SKYCITY_FIRE_VERIFICATION',json.dumps(self.report))
 def tick(self,dt):
  try:
   now=time.monotonic()
   assert now-self.started<90,'PIE timed out in '+self.phase
   if self.phase=='startup':
    self.world=self.ed.get_game_world()
    if not self.world:return
    self.hero=unreal.GameplayStatics.get_player_pawn(self.world,0)
    if not self.hero:return
    self.report['hero']=self.hero.get_name()
    self.controller=unreal.GameplayStatics.get_player_controller(self.world,0)
    self.controller.disable_input(self.controller)
    self.combat=self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
    self.elements=self.hero.get_component_by_class(unreal.AscendElementComponent)
    self.canvas=self.hero.get_component_by_class(unreal.FluidNinjaCppComponent)
    if not self.combat or not self.elements or not self.canvas or not self.canvas.get_editor_property('init_done'):return
    assert self.elements.set_element(unreal.AscendElement.FIRE)
    self.env=next(s for s in unreal.ObjectIterator(unreal.AscendEnvironmentSubsystem) if s.get_outer()==self.world)
    self.env.refresh_foliage()
    grass=[]
    for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.Actor):
     for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
      m=c.get_editor_property('static_mesh')
      if m and '/PainterlyGrass/' in m.get_path_name() and c.get_instance_count():grass.append(c)
    assert grass
    self.test_grass=grass[0]
    p=grass[0].get_instance_transform(0,world_space=True).translation
    self.hero.set_actor_location(p+unreal.Vector(0,0,100),False,True)
    self.report['grass_position']=[p.x,p.y,p.z]
    self.phase='warmup';self.until=now+3
   elif self.phase=='warmup' and now>=self.until:
    self.phase='idle';self.until=now+2
    unreal.SystemLibrary.execute_console_command(self.world,'Trace.File D:/JoJoEngine/ProjectAscend/Saved/Profiling/FireTrace/burn_scale_after.utrace cpu,frame,gpu,bookmark')
    self.tracing=True
   elif self.phase=='idle' and now>=self.until:
    self.phase='light_combo';self.until=now+24;self.next_attack=now;self.next_move=now+2;self.move_index=0
   elif self.phase=='light_combo':
    if now>=self.next_move:
     self.move_index+=1
     c=self.test_grass
     p=c.get_instance_transform((self.move_index*37)%c.get_instance_count(),world_space=True).translation
     self.hero.set_actor_location(p+unreal.Vector(0,0,100),False,True)
     self.next_move=now+2
    self.report['peak_burning_cells']=max(self.report.get('peak_burning_cells',0),self.env.get_burning_cell_count())
    if now>=self.next_attack:
     self.report['attacks'].append({'phase':self.phase,'accepted':self.combat.request_attack(False)})
     self.next_attack=now+.18
    if now>=self.until:
     self.combat.cancel_attack();self.report['cancel_immediate']=not self.combat.is_attacking();self.phase='recovery';self.until=now+1
   elif self.phase=='recovery' and now>=self.until:
    self.report['cancel_clears_attack']=not self.combat.is_attacking()
    assert self.report['cancel_clears_attack']
    self.phase='heavy_combo';self.until=now+3;self.next_attack=now
   elif self.phase=='heavy_combo':
    if now>=self.next_attack:
     self.report['attacks'].append({'phase':self.phase,'accepted':self.combat.request_attack(True)})
     self.next_attack=now+.3
    if now>=self.until:self.phase='stop_input';self.until=now+3
   elif self.phase=='stop_input' and now>=self.until:
    self.report['burning_cells']=self.env.get_burning_cell_count()
    self.report['scene_canvases']=self.env.get_scene_canvas_count()
    assert self.report['burning_cells']>0,'Actual character wind did not ignite grass'
    assert self.report['scene_canvases']==0
    self.report['stopping_input_finishes_attack']=not self.combat.is_attacking()
    assert self.report['stopping_input_finishes_attack']
    self.finish()
  except Exception:self.finish(traceback.format_exc())
unreal._skycity_fire_verification=SkyCityFireVerification()


