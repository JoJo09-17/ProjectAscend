import unreal,json
from pathlib import Path
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
montage=profile.light_attacks[2].montage
deps=unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(montage.get_outer().get_path_name(),unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
seq=[unreal.load_asset(str(p)) for p in deps if isinstance(unreal.load_asset(str(p)),unreal.AnimSequence)][0]
rows=[]
for frame in range(int(seq.get_play_length()*60)+1):
 t=min(frame/60,seq.get_play_length()-.0001)
 pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
 hand=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD)
 root=unreal.AnimPoseExtensions.get_bone_pose(pose,'root',unreal.AnimPoseSpaces.WORLD)
 weapon=unreal.MathLibrary.compose_transforms(profile.weapon_attachments[0].offset,hand)
 tip=unreal.MathLibrary.transform_location(weapon,unreal.Vector(0,0,100))
 rows.append({'t':t,'root':list(root.translation.to_tuple()),'base':list(weapon.translation.to_tuple()),'tip':list(tip.to_tuple())})
out=Path(unreal.Paths.project_saved_dir())/'SaberLightThirdMotion.json'
out.write_text(json.dumps(rows,indent=2))
print('SAMPLES',len(rows),str(out))
