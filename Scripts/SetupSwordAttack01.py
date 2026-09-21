"""Retarget the purchased Sword Attack01 combo and update only Saber light attacks."""
import unreal,json
from pathlib import Path
tools=unreal.AssetToolsHelpers.get_asset_tools()
root='/Game/Combat/Melee'
source_root='/Game/ArtAsset/Animations/Sword_Animations'
def load(path):
 asset=unreal.load_asset(path);assert asset,path;return asset
source=load(source_root+'/Demo/Mannequins/Character/Meshes/SKM_Manny')
target=load('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
source_rig_path=root+'/Rigs/IKR_SwordSource'
rig=unreal.load_asset(source_rig_path) or unreal.EditorAssetLibrary.duplicate_asset(root+'/Rigs/IKR_Manny',source_rig_path)
assert unreal.IKRigController.get_controller(rig).set_skeletal_mesh(source)
unreal.EditorAssetLibrary.save_loaded_asset(rig)
rtg_path=root+'/Rigs/RTG_Sword_Manny'
rtg=unreal.load_asset(rtg_path) or unreal.EditorAssetLibrary.duplicate_asset('/Game/Combat/Ranged/Rigs/RTG_Archer_Manny',rtg_path)
controller=unreal.IKRetargeterController.get_controller(rtg)
for side,ik in [(unreal.RetargetSourceOrTarget.SOURCE,rig),(unreal.RetargetSourceOrTarget.TARGET,load(root+'/Rigs/IKR_Manny'))]:
 controller.set_ik_rig(side,ik)
 controller.assign_ik_rig_to_all_ops(side,ik)
 controller.reset_retarget_pose('Default Pose',[],side)
controller.auto_map_chains(unreal.AutoMapChainType.EXACT,True)
controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
unreal.EditorAssetLibrary.save_loaded_asset(rtg)
profile=load(root+'/Profiles/DA_Saber_Manny')
old=list(profile.get_editor_property('light_attacks'));assert old
heavy_before=profile.get_editor_property('heavy_attack').get_editor_property('montage').get_path_name()
attacks=[];report={'status':'preparing','profile':profile.get_path_name(),'retargeter':rtg.get_path_name(),'attacks':[]}
windows=[(.10,.27),(.13,.48),(.10,.22),(.17,.40)]
for i in range(1,5):
 source_path=source_root+'/Animations/Sequence2/02_Attack/01_Combo_Attack_01/Combo_Attack_01_'+str(i).zfill(2)+'_Seq'
 original=load(source_path)
 assert original.get_editor_property('skeleton')==source.get_editor_property('skeleton')
 seq_path=root+'/Manny/SwordAttack01/Manny_Saber_'+original.get_name()
 seq=unreal.load_asset(seq_path)
 if not seq:
  result=unreal.IKRetargetBatchOperation.duplicate_and_retarget([unreal.EditorAssetLibrary.find_asset_data(source_path)],source,target,rtg,prefix='Manny_Saber_',include_referenced_assets=False,overwrite_existing_files=False)
  assert len(result)==1
  seq=result[0].get_asset()
  assert unreal.EditorAssetLibrary.rename_asset(seq.get_path_name(),seq_path)
 assert seq.get_editor_property('skeleton')==target.get_editor_property('skeleton')
 assert unreal.AscendMeleeEditorLibrary.bake_pelvis_root_motion(seq)
 seq.set_editor_property('enable_root_motion',True);seq.set_editor_property('force_root_lock',True)
 unreal.EditorAssetLibrary.save_loaded_asset(seq,only_if_is_dirty=False)
 name='AM_Manny_Saber_Combo_01_'+str(i).zfill(2)
 montage_path=root+'/Montages/'+name
 montage=unreal.load_asset(montage_path)
 if not montage:
  factory=unreal.AnimMontageFactory();factory.set_editor_property('source_animation',seq);factory.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
  montage=tools.create_asset(name,root+'/Montages',unreal.AnimMontage,factory)
 assert unreal.AscendMeleeEditorLibrary.set_montage_slot(montage,'MeleeSlot')
 start,duration=windows[i-1]
 assert unreal.AscendMeleeEditorLibrary.set_melee_window(montage,start,duration)
 for key in ['blend_in','blend_out']:
  blend=montage.get_editor_property(key);blend.set_editor_property('blend_time',.10);montage.set_editor_property(key,blend)
 unreal.EditorAssetLibrary.save_loaded_asset(montage,only_if_is_dirty=False)
 stats=old[min(i-1,len(old)-1)]
 attack=unreal.AscendMeleeAttack()
 attack.set_editor_property('montage',montage)
 for field in ['damage','damage_multiplier','play_rate']:attack.set_editor_property(field,stats.get_editor_property(field))
 attacks.append(attack)
 assert unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage)==1
 report['attacks'].append({'source':original.get_path_name(),'sequence':seq.get_path_name(),'montage':montage.get_path_name(),'length':seq.get_play_length(),'hit_start':start,'hit_end':start+duration})
# Apply the profile only after all four assets have been successfully authored.
profile.set_editor_property('light_attacks',attacks)
assert profile.get_editor_property('heavy_attack').get_editor_property('montage').get_path_name()==heavy_before
unreal.EditorAssetLibrary.save_loaded_asset(profile,only_if_is_dirty=False)
report['status']='complete'
Path(unreal.Paths.project_saved_dir(),'SwordAttack01Setup.json').write_text(json.dumps(report,indent=2))
unreal.log('SWORD_ATTACK01_SETUP_COMPLETE')
