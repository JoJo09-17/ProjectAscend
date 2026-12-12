"""Apply the agreed recovery pass without rebuilding clips or their FX notifies."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assets=unreal.EditorAssetLibrary
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
backup='/Game/Combat/Saber/LightRecoveryBackup/'
def keep(asset):
 path=backup+asset.get_name()
 if not assets.does_asset_exist(path):
  assert assets.duplicate_asset(asset.get_path_name().split('.')[0],path)
  assert assets.save_asset(path,False)
keep(profile)
lights=list(profile.light_attacks);follows=list(profile.light_third_follow_ups)
rows=[]
for label,attack,time,blend in [('Light3A',lights[2],.125,.10),('Light3B',follows[0],.125,.10),('Light3C',follows[1],.125,.10),('Light4',lights[3],.62,.14)]:
 montage=attack.montage;keep(montage)
 before=[e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(montage)]
 attack.set_editor_property('movement_recovery_time',time)
 attack.set_editor_property('movement_recovery_blend_time',blend)
 if label!='Light4':
  assert unreal.AscendMeleeEditorLibrary.configure_smooth_montage(montage,.025,.10)
  # Fade from the end of the short clip, never across its damage window.
  montage.set_editor_property('blend_out_trigger_time',0.)
 assert before==[e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(montage)]
 assert assets.save_loaded_asset(montage,False)
 rows.append(dict(stage=label,montage=montage.get_path_name(),movement_recovery_time=time,movement_recovery_blend_time=blend,notifies_preserved=True))
profile.set_editor_property('light_attacks',lights)
profile.set_editor_property('light_third_follow_ups',follows)
assert assets.save_loaded_asset(profile,False)
assert profile.light_attacks[0].movement_recovery_time<0 and profile.light_attacks[1].movement_recovery_time<0
Path(unreal.Paths.project_saved_dir(),'HellGirlLightRecoveryConfig.json').write_text(json.dumps(rows,indent=2))
print('HELLGIRL_RECOVERY_CONFIGURED',rows)
