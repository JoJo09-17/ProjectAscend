"""Shared value comparisons and independent inline FX configuration copies."""
import unreal
FIELDS={
 'bursts':('template','location_offset','rotation_offset','scale','absolute_scale','attached','socket_name','attachment_target','weapon_socket_name','source_particles_local_space','max_lifetime','bind_ninja_canvas'),
 'weapon_trails':('niagara_system','socket_name','location_offset','rotation_offset','scale','tail_lifetime'),
 'canvas_parameters':('parameters','priority','hold_until_montage_ends')}
FIELDS={k:v+('notify_color','should_fire_in_editor') for k,v in FIELDS.items()}
def value(v):
 if isinstance(v,unreal.Object):return v.get_path_name()
 if hasattr(v,'export_text'):return v.export_text()
 if isinstance(v,(unreal.Array,list,tuple)):return [value(x) for x in v]
 return str(v)
def snapshot(cue):
 return dict(mode=str(cue.mode),**{field:[{p:value(n.get_editor_property(p)) for p in fields} for n in cue.get_editor_property(field)] for field,fields in FIELDS.items()})
def water_copy(source,water,trail):
 entry=unreal.AscendElementFXCue();entry.set_editor_property('mode',source.mode)
 for field,fields in FIELDS.items():
  copies=[]
  for original in source.get_editor_property(field):
   copy=unreal.new_object(type(original),outer=water)
   for p in fields:copy.set_editor_property(p,original.get_editor_property(p))
   if field=='weapon_trails':copy.set_editor_property('niagara_system',trail)
   copies.append(copy)
  entry.set_editor_property(field,copies)
 return entry
def attacks(profile):
 rows=[(f'Saber.Heavy{i+1:02d}',a.montage) for i,a in enumerate(profile.heavy_attacks)]
 rows += [(f'Saber.LightFourthHeavy{i+1:02d}',a.montage) for i,a in enumerate(profile.light_fourth_heavy_follow_ups)]
 for field,label in [('saber_skill1','Skill1'),('saber_skill2','Skill2'),('saber_ultimate','Ultimate')]:
  skill=profile.get_editor_property(field)
  if skill:rows += [(f'Saber.{label}.Stage{i+1:02d}',a.montage) for i,a in enumerate(skill.stages)]
 return rows
