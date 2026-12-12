"""Append remaining active Saber attack/skill recipes; preserve existing tuning."""
import unreal,json,sys
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
from SaberElementFXConfig import attacks,snapshot,water_copy
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assets=unreal.EditorAssetLibrary;anim=unreal.AnimationLibrary
folder='/Game/Combat/FX/Saber/Light/'
fxset=unreal.load_asset(folder+'DA_SaberFX_Light_Set')
fire=unreal.load_asset(folder+'DA_SaberFX_Fire');water=unreal.load_asset(folder+'DA_SaberFX_Water')
trail=unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterTrail')
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
before_fire={str(k):snapshot(v) for k,v in fire.cues.items()}
before_water={str(k):snapshot(v) for k,v in water.cues.items()}
report=[];seen=set()
for action,montage in attacks(profile):
 assert montage
 if montage.get_path_name() in seen:continue
 seen.add(montage.get_path_name())
 backup=folder+'LegacyBackup/'+montage.get_name()
 if not assets.does_asset_exist(backup):
  assert assets.duplicate_asset(montage.get_path_name().split('.')[0],backup)
  assert assets.save_asset(backup,False)
 count=fxset.migrate_montage(montage,fire,action)
 assert count>=0,action
 events=anim.get_animation_notify_events(montage)
 markers=[e for e in events if isinstance(e.notify,unreal.AscendElementFXNotify) or isinstance(e.notify_state_class,unreal.AscendElementFXWindow)]
 placeholder=False
 if not markers:
  # No authored elemental FX: expose a silent window at the real strike phase.
  # No invented flame, timing change, or gameplay notify replacement.
  damage=[e for e in events if isinstance(e.notify_state_class,(unreal.AscendFighterSkillWindow,unreal.AscendMeleeWindow))]
  assert damage,('No strike timing for placeholder',action)
  start=min(anim.get_anim_notify_event_trigger_time(e) for e in damage)
  end=max(anim.get_anim_notify_event_trigger_time(e)+anim.get_anim_notify_event_duration(e) for e in damage)
  key=action+'.Effects'
  entries=dict(fire.cues);assert key not in [str(k) for k in entries]
  entries[key]=unreal.AscendElementFXCue();fire.set_editor_property('cues',entries)
  track='Element FX'
  if track not in [str(t) for t in anim.get_animation_notify_track_names(montage)]:anim.add_animation_notify_track(montage,track)
  marker=anim.add_animation_notify_state_event(montage,track,start,end-start,unreal.AscendElementFXWindow)
  marker.set_editor_property('set',fxset);marker.set_editor_property('cue',key)
  placeholder=True
 assert assets.save_loaded_asset(fire,False)
 assert assets.save_loaded_asset(montage,False)
 report.append(dict(action=action,montage=montage.get_path_name(),backup=backup,converted=count,empty_window_added=placeholder))
water_entries=dict(water.cues);newkeys=[]
for key,cue in fire.cues.items():
 if key not in water_entries:
  water_entries[key]=water_copy(cue,water,trail);newkeys.append(str(key))
water.set_editor_property('cues',water_entries)
assert assets.save_loaded_asset(water,False)
for name in ('Thunder','Wind','Earth'):
 preset=unreal.load_asset(folder+'DA_SaberFX_'+name);entries=dict(preset.cues)
 for key in fire.cues:
  if key not in entries:
   cue=unreal.AscendElementFXCue();cue.set_editor_property('mode',unreal.AscendFXOverride.INHERIT);entries[key]=cue
 preset.set_editor_property('cues',entries);assert assets.save_loaded_asset(preset,False)
for k,v in before_fire.items():assert snapshot(fire.cues[k])==v,('Existing fire tuning changed',k)
for k,v in before_water.items():assert snapshot(water.cues[k])==v,('Existing water tuning changed',k)
out=dict(montages=report,new_water_cues=newkeys,total_fire_cues=len(fire.cues),total_water_cues=len(water.cues),existing_tuning_preserved=True)
Path(unreal.Paths.project_saved_dir(),'RemainingSaberElementFXMigration.json').write_text(json.dumps(out,indent=2),encoding='utf8')
print('SABER_REMAINING_FX_MIGRATED',out)
