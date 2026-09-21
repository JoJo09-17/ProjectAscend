import unreal,json,math
from pathlib import Path
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
setup=json.loads(Path(unreal.Paths.project_saved_dir(),'SwordAttack01Setup.json').read_text())
attacks=list(profile.get_editor_property('light_attacks'));assert len(attacks)==4
report={'status':'checking','attacks':[]}
for attack,expected in zip(attacks,setup['attacks']):
 montage=attack.get_editor_property('montage')
 assert montage.get_path_name()==expected['montage']
 assert montage.get_editor_property('skeleton')==target.get_editor_property('skeleton')
 assert str(unreal.AscendMeleeEditorLibrary.get_montage_slot(montage))=='MeleeSlot'
 assert unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage)==1
 sequence=unreal.load_asset(expected['sequence'])
 assert sequence.get_editor_property('enable_root_motion')
 assert sequence.get_editor_property('force_root_lock')
 # Inspect authored root translation without extraction/locking; never save these temporary inspection flags.
 sequence.set_editor_property('enable_root_motion',False);sequence.set_editor_property('force_root_lock',False)
 samples=[]
 for time in [0,expected['hit_start'],(expected['hit_start']+expected['hit_end'])/2,expected['hit_end'],sequence.get_play_length()]:
  pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence,time,unreal.AnimPoseEvaluationOptions())
  bones={name:unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD).translation for name in ['root','pelvis','head','hand_r','foot_r']}
  assert all(math.isfinite(v) for p in bones.values() for v in [p.x,p.y,p.z])
  assert (bones['head']-bones['pelvis']).length()>30, 'Retargeted body collapsed'
  assert (bones['hand_r']-bones['pelvis']).length()>15, 'Retargeted arm collapsed'
  samples.append({'time':time,'root':[bones['root'].x,bones['root'].y,bones['root'].z]})
 report['attacks'].append({'montage':montage.get_path_name(),'samples':samples})
saber=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/AI/BP_Saber'))
assert saber.get_component_by_class(unreal.AscendMeleeCombatComponent).get_editor_property('profile')==profile
report['status']='complete'
Path(unreal.Paths.project_saved_dir(),'SwordAttack01Verification.json').write_text(json.dumps(report,indent=2))
unreal.log('SWORD_ATTACK01_VERIFIED')
