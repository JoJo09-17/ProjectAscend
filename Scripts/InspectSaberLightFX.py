import unreal,json
from pathlib import Path
rows=[]
for name,path in [('HellGirl','/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'),('Manny','/Game/Combat/Melee/Profiles/DA_Saber_Manny')]:
 p=unreal.load_asset(path)
 for label,a in [(f'Light{i+1}',a) for i,a in enumerate(p.light_attacks)]+[(f'Light3Follow{i+1}',a) for i,a in enumerate(p.light_third_follow_ups)]:
  m=a.montage
  events=[]
  for e in unreal.AnimationLibrary.get_animation_notify_events(m):
   n=e.notify or e.notify_state_class
   events.append(dict(time=unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),duration=unreal.AnimationLibrary.get_anim_notify_event_duration(e),cls=n.get_class().get_name() if n else '',data=n.export_text() if hasattr(n,'export_text') else str(n)))
  rows.append(dict(role=name,stage=label,montage=m.get_path_name(),events=events))
Path(unreal.Paths.project_saved_dir(),'SaberLightFXBefore.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
print(rows)
