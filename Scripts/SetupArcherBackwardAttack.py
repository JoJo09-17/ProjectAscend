import json
from pathlib import Path
import unreal

library = unreal.AscendMeleeEditorLibrary
assets = unreal.EditorAssetLibrary
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
stages = list(profile.ranged_light_stages)
montages = [s.montage for s in stages] or list(profile.get_editor_property('ranged_light_montages'))
assert len(montages) == 4
source_sequence = unreal.load_asset('/Game/Combat/Ranged/Manny/Manny_Archer_AS_Combo_Attack_05_03_Seq')
source_montage = unreal.load_asset('/Game/Combat/Ranged/Montages/AM_Manny_Archer_Combo_05_03')
sequence_path = '/Game/Combat/Ranged/Manny/Manny_Archer_AS_Combo_Attack_05_03_Backward_Seq'
montage_path = '/Game/Combat/Ranged/Montages/AM_Manny_Archer_Combo_05_03_Backward'
assert source_sequence and source_montage
assert montages[2] == source_montage or montages[2].get_path_name().split('.')[0] == montage_path
sequence = unreal.load_asset(sequence_path) if assets.does_asset_exist(sequence_path) else None
if not sequence:
    sequence = assets.duplicate_asset(source_sequence.get_path_name().split('.')[0], sequence_path)
    assert sequence and library.scale_attack_root_translation(sequence, unreal.Vector(-1,-1,1))
    assert assets.save_loaded_asset(sequence, False)
montage = unreal.load_asset(montage_path) if assets.does_asset_exist(montage_path) else None
if not montage:
    montage = assets.duplicate_asset(source_montage.get_path_name().split('.')[0], montage_path)
assert montage and library.replace_montage_sequence(montage, sequence)
timing = library.get_ranged_timing(source_montage)
release_times = [11 / 60, .30, .45]
current = list(library.get_ranged_release_times(montage))
if len(current) != 3 or any(abs(a-b) > .0001 for a,b in zip(current, release_times)):
    blend_out = montage.get_editor_property('blend_out')
    blend_time = montage.get_editor_property('blend_in').get_editor_property('blend_time')
    assert library.set_ranged_combo_timing(montage, release_times, timing.y, timing.z, blend_time)
    montage.set_editor_property('blend_out', blend_out)
assert assets.save_loaded_asset(montage, False)
assert abs(montage.get_play_length()-source_montage.get_play_length()) < .0001
assert abs(library.get_ranged_timing(montage).y - timing.y) < .0001
assert library.get_montage_slot(montage) == library.get_montage_slot(source_montage)
assert sequence.get_editor_property('enable_root_motion')

# Read raw poses without root locking, restoring authored settings before saving anything.
samples=[]
settings=[]
try:
    for asset in [source_sequence, sequence]:
        settings.append((asset, asset.get_editor_property('enable_root_motion'), asset.get_editor_property('force_root_lock')))
        asset.set_editor_property('enable_root_motion',False)
        asset.set_editor_property('force_root_lock',False)
    options=unreal.AnimPoseEvaluationOptions()
    def bone(asset,time,name,space):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(asset,time,options)
        return unreal.AnimPoseExtensions.get_bone_pose(pose,name,space)
    origin=bone(source_sequence,0,'root',unreal.AnimPoseSpaces.WORLD).translation
    new_origin=bone(sequence,0,'root',unreal.AnimPoseSpaces.WORLD).translation
    for time in [0,library.get_ranged_timing(montage).x,library.get_ranged_timing(montage).y,sequence.get_play_length()]:
        old=bone(source_sequence,time,'root',unreal.AnimPoseSpaces.WORLD)
        new=bone(sequence,time,'root',unreal.AnimPoseSpaces.WORLD)
        delta=old.translation-origin; reversed_delta=new.translation-new_origin
        assert abs(delta.x+reversed_delta.x)<.1 and abs(delta.y+reversed_delta.y)<.1 and abs(delta.z-reversed_delta.z)<.1
        for name in ['root','pelvis','hand_l','hand_r']:
            a=bone(source_sequence,time,name,unreal.AnimPoseSpaces.LOCAL)
            b=bone(sequence,time,name,unreal.AnimPoseSpaces.LOCAL)
            assert abs(abs(sum(getattr(a.rotation,k)*getattr(b.rotation,k) for k in ['x','y','z','w']))-1)<.0001
            if name!='root': assert (a.translation-b.translation).length()<.01
        samples.append({'time':time,'original_cm':[delta.x,delta.y,delta.z],'backward_cm':[reversed_delta.x,reversed_delta.y,reversed_delta.z]})
    assert any(abs(row['original_cm'][1])>1 for row in samples), 'No forward motion detected'
finally:
    for asset,root_motion,force_lock in settings:
        asset.set_editor_property('enable_root_motion',root_motion)
        asset.set_editor_property('force_root_lock',force_lock)

before=[m.get_path_name() for m in montages]
montages[2]=montage
profile.set_editor_property('ranged_light_montages',montages)
if stages:
    stages[2].set_editor_property('montage',montage)
    volley = stages[2].bezier_volley
    volley.enabled = True
    stages[2].bezier_volley = volley
    profile.set_editor_property('ranged_light_stages',stages)
assert assets.save_loaded_asset(profile,False)
saved=Path(unreal.Paths.project_saved_dir())
baseline_path=saved/'ArcherStatesSetup.json'
baseline=json.loads(baseline_path.read_text())
assert baseline['attack_signature']['light'] in [before,[m.get_path_name() for m in montages]]
# The intentional third-attack replacement becomes the locomotion preservation baseline.
baseline['attack_signature']['light']=[m.get_path_name() for m in montages]
baseline_path.write_text(json.dumps(baseline,indent=2))
(saved/'ArcherBackwardAttackSetup.json').write_text(json.dumps({'status':'complete','original':source_montage.get_path_name(),'backward':montage.get_path_name(),'samples':samples},indent=2))
unreal.log('ARCHER_BACKWARD_ATTACK_VERIFIED')
