import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Animations/Sword_Animations'
out={'sequences':[],'meshes':[]}
for mesh_path in ['/Demo/Mannequins/Character/Meshes/SKM_Manny','/Demo/Mannequins/Character/Meshes/SK_Mannequin','/Demo/Mannequin_UE4/Character/Mesh/SK_Mannequin']:
 mesh=unreal.load_asset(root+mesh_path)
 if isinstance(mesh,unreal.SkeletalMesh):out['meshes'].append({'path':mesh.get_path_name(),'skeleton':mesh.get_editor_property('skeleton').get_path_name()})
lib=getattr(unreal,'AnimationLibrary',getattr(unreal,'AnimationBlueprintLibrary',None))
for variant in ['Sequence1','Sequence2']:
 for i in range(1,5):
  path=root+'/Animations/'+variant+'/02_Attack/01_Combo_Attack_01/Combo_Attack_01_'+str(i).zfill(2)+'_Seq'
  seq=unreal.load_asset(path);assert seq,path
  row={'path':seq.get_path_name(),'skeleton':seq.get_editor_property('skeleton').get_path_name(),'length':seq.get_play_length(),'root_motion':seq.get_editor_property('enable_root_motion'),'notifies':[],'samples':[]}
  for event in lib.get_animation_notify_events(seq):row['notifies'].append(str(event))
  for frame in range(int(seq.get_play_length()*30)+1):
   t=frame/30
   pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
   values={'time':round(t,3)}
   for bone in ['root','pelvis','hand_r']:
    transform=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD)
    values[bone]=[round(v,3) for v in [transform.translation.x,transform.translation.y,transform.translation.z]]
   row['samples'].append(values)
  out['sequences'].append(row)
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
out['current_light']=[entry.get_editor_property('montage').get_path_name() for entry in profile.get_editor_property('light_attacks')]
out['heavy']=profile.get_editor_property('heavy_attack').get_editor_property('montage').get_path_name()
Path(unreal.Paths.project_saved_dir(),'SwordAttack01Inspection.json').write_text(json.dumps(out,indent=2))
unreal.log('SWORD_ATTACK01_INSPECTED')
