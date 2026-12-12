import unreal,json
from pathlib import Path
folder='/Game/ArtAsset/Character/HellGirl/Gameplay/Animations'
rows=[]
for path in unreal.EditorAssetLibrary.list_assets(folder,recursive=True,include_folder=False):
 m=unreal.load_asset(path)
 if not isinstance(m,unreal.AnimMontage):continue
 events=[]
 for e in unreal.AnimationLibrary.get_animation_notify_events(m):
  n=e.notify or e.notify_state_class
  if n:events.append(dict(cls=n.get_class().get_name(),time=unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),duration=unreal.AnimationLibrary.get_anim_notify_event_duration(e)))
 rows.append(dict(path=m.get_path_name(),events=events))
Path(unreal.Paths.project_saved_dir(),'RemainingSaberFXInventory.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
for r in rows:print(r['path'],[e['cls'] for e in r['events']])
