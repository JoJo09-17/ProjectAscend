"""Run in editor: verify material burn mask inside/outside an actual blade box."""
import unreal, time, json, traceback
from pathlib import Path
class MaterialBurnCheck:
 def __init__(self):
  self.level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
  assert not self.level.is_in_play_in_editor()
  self.perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
  self.old=self.perf.get_editor_property('bThrottleCPUWhenNotForeground')
  self.perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
  self.phase='start';self.start=time.monotonic();self.report={}
  self.h=unreal.register_slate_post_tick_callback(self.tick)
  self.level.editor_request_begin_play()
 def finish(self,error=None):
  unreal.unregister_slate_post_tick_callback(self.h)
  self.perf.set_editor_property('bThrottleCPUWhenNotForeground',self.old)
  self.report['error']=error
  out=Path(unreal.Paths.project_saved_dir(),'EnvironmentCombustion/MaterialOnlyCheck.json');out.parent.mkdir(parents=True,exist_ok=True)
  out.write_text(json.dumps(self.report,indent=2))
  self.level.editor_request_end_play()
  print('MATERIAL_BURN_CHECK',json.dumps(self.report))
 def tick(self,dt):
  try:
   now=time.monotonic()
   assert now-self.start<90,'Timed out'
   if self.phase=='start':
    if now-self.start<5:return
    self.world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if not self.world:return
    self.env=next(s for s in unreal.ObjectIterator(unreal.AscendEnvironmentSubsystem) if s.get_outer()==self.world)
    self.env.refresh_foliage()
    assert not self.env.profile.get_editor_property('bEnableNinjaPresentation')
    assert not self.env.profile.get_editor_property('bEnableFireSpread')
    grass=[]
    for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.Actor):
     for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
      m=c.get_editor_property('static_mesh')
      if m and '/PainterlyGrass/' in m.get_path_name() and c.get_instance_count():grass.append(c)
    assert grass
    self.p=grass[0].get_instance_transform(0,world_space=True).translation
    pose=unreal.Transform(location=self.p)
    self.env.apply_element_box_sweep(pose,pose,unreal.Vector(40,3,80),unreal.AscendElement.FIRE,1)
    self.phase='burn';self.until=now+1
   elif now>=self.until:
    state=self.env.get_burn_state(self.p)
    assert state.burning and state.fuel<1,'Material state did not burn'
    assert self.env.get_scene_canvas_count()==0,'Unexpected scene Ninja canvas'
    actors=unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendSceneFluidActor)
    assert not actors,'Unexpected scene fluid actor'
    mask=self.env.get_editor_property('burn_mask');rect=self.env.get_editor_property('burn_world_rect')
    assert mask
    def sample(p):
     x=int((p.x-rect.r)/rect.b*mask.size_x);y=int((p.y-rect.g)/rect.a*mask.size_y)
     c=unreal.RenderingLibrary.read_render_target_raw_pixel(self.world,mask,x,y,normalize=False)
     return [c.r,c.g,c.b,c.a]
    inside=sample(self.p);outside=sample(self.p+unreal.Vector(0,15,0))
    assert inside[0]>0 and inside[1]>0,inside
    assert max(outside[:3])<.001,outside
    self.report.update(scene_canvases=0,inside=inside,outside=outside,burning=True,fuel=state.fuel)
    self.finish()
  except Exception:self.finish(traceback.format_exc())
unreal._material_burn_check=MaterialBurnCheck()
