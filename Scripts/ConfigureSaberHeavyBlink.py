"""Enable the Saber heavy finisher's locked-target rear blink without resetting other tuning."""
import json
from pathlib import Path
import unreal

PROFILE='/Game/Combat/Melee/Profiles/DA_Saber_Manny'
BLINK_TIME=.12
DISTANCE=110.0
MAX_RANGE=1200.0
profile=unreal.load_asset(PROFILE)
stages=profile.get_editor_property('heavy_attacks')
assert len(stages)==4
rebuilt=[]
for index,old in enumerate(stages):
    attack=unreal.AscendMeleeAttack()
    for field in ['montage','damage','damage_multiplier','play_rate','combo_transition_time','hit_feedback_scale']:
        attack.set_editor_property(field,old.get_editor_property(field))
    attack.set_editor_property('blink_behind_locked_target',index==3)
    attack.set_editor_property('blink_behind_distance',DISTANCE)
    attack.set_editor_property('blink_max_target_range',MAX_RANGE)
    montage=attack.get_editor_property('montage')
    assert montage
    if index==3:
        assert unreal.AscendMeleeEditorLibrary.set_melee_blink_time(montage,BLINK_TIME)
    rebuilt.append(attack)
profile.modify()
profile.set_editor_property('heavy_attacks',rebuilt)
assert unreal.EditorAssetLibrary.save_loaded_asset(rebuilt[3].get_editor_property('montage'),False)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
saved=profile.get_editor_property('heavy_attacks')
assert [x.get_editor_property('blink_behind_locked_target') for x in saved]==[False,False,False,True]
assert unreal.AscendMeleeEditorLibrary.get_melee_blink_notify_count(saved[3].get_editor_property('montage'))==1
report={'status':'complete','profile':PROFILE,'montage':saved[3].get_editor_property('montage').get_path_name(),
        'notify_time':BLINK_TIME,'behind_distance':DISTANCE,'max_target_range':MAX_RANGE}
Path(unreal.Paths.project_saved_dir(),'SaberHeavyBlink.json').write_text(json.dumps(report,indent=2))
unreal.log('SABER_HEAVY_BLINK_CONFIGURED')
