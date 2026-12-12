"""Enable shared Saber combo ordinals while preserving all authored stage tuning."""
import json
from pathlib import Path
import unreal

path='/Game/Combat/Melee/Profiles/DA_Saber_Manny'
profile=unreal.load_asset(path)
assert profile
fields=['montage','damage','damage_multiplier','play_rate','combo_transition_time',
        'hit_feedback_scale','blink_behind_locked_target','blink_behind_distance','blink_max_target_range']
def signature():
    return {chain:[{field:(value.get_path_name() if isinstance(value,unreal.Object) else value)
                        for field in fields for value in [stage.get_editor_property(field)]}
                   for stage in profile.get_editor_property(chain)] for chain in ['light_attacks','heavy_attacks']}
before=signature()
assert len(before['light_attacks'])==len(before['heavy_attacks'])==4
profile.modify()
profile.set_editor_property('allow_mixed_combos',True)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
assert profile.get_editor_property('allow_mixed_combos')
assert signature()==before, 'Mixed input configuration changed authored attack tuning'
Path(unreal.Paths.project_saved_dir(),'SaberMixedCombos.json').write_text(json.dumps(
    {'status':'complete','profile':path,'allow_mixed_combos':True,'preserved_stages':before},indent=2))
unreal.log('SABER_MIXED_COMBOS_CONFIGURED')
