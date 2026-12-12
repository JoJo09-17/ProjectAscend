import unreal,json
from pathlib import Path
p=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
rows=[]
for label,a in [(f'Light{i+1}',a) for i,a in enumerate(p.light_attacks)]+[(f'Light3Follow{i+1}',a) for i,a in enumerate(p.light_third_follow_ups)]:
 m=a.montage
 rows.append(dict(stage=label,montage=m.get_path_name(),length=m.get_play_length(),rate=a.play_rate,transition=a.combo_transition_time,blend_in=m.get_editor_property('blend_in').export_text(),blend_out=m.get_editor_property('blend_out').export_text(),events=[dict(cls=(e.notify or e.notify_state_class).get_class().get_name(),time=unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),duration=unreal.AnimationLibrary.get_anim_notify_event_duration(e)) for e in unreal.AnimationLibrary.get_animation_notify_events(m) if e.notify or e.notify_state_class]))
print(json.dumps(rows))
Path(unreal.Paths.project_saved_dir(),'HellGirlLightRecoveryBefore.json').write_text(json.dumps(rows,indent=2))

