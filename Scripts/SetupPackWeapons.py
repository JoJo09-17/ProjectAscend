import unreal,json
from pathlib import Path

def attachment(sequence_path, source_bone, target_bone, mesh_path):
    sequence=unreal.load_asset(sequence_path)
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence,.2,unreal.AnimPoseEvaluationOptions())
    source=unreal.AnimPoseExtensions.get_bone_pose(pose,source_bone,unreal.AnimPoseSpaces.WORLD)
    hand=unreal.AnimPoseExtensions.get_bone_pose(pose,target_bone,unreal.AnimPoseSpaces.WORLD)
    item=unreal.AscendWeaponAttachment()
    item.set_editor_property('bone',target_bone)
    item.set_editor_property('offset',unreal.MathLibrary.make_relative_transform(source,hand))
    mesh=unreal.load_asset(mesh_path)
    assert mesh
    if isinstance(mesh,unreal.SkeletalMesh): item.set_editor_property('skeletal_mesh',mesh)
    else: item.set_editor_property('static_mesh',mesh)
    return item

sword_sequence='/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack/01_Combo_Attack_01/Combo_Attack_01_01_Seq'
archer_sequence='/Game/ArtAsset/Animations/Archer/Animation/Sequence/02_Attack/05_Combo_Attack_05/AS_Combo_Attack_05_01_Seq'
saber=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
archer=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
saber.set_editor_property('weapon_attachments',[attachment(sword_sequence,'weapon_r1','hand_r','/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequin_UE4/Character/Mesh/Sword')])
saber.set_editor_property('blade_base_offset',unreal.Vector(0,12,0))
saber.set_editor_property('blade_rotation',unreal.Rotator(pitch=0,yaw=90,roll=0))
saber.set_editor_property('blade_length',156)
root='/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Meshes/'
archer.set_editor_property('weapon_attachments',[attachment(archer_sequence,'Weapon_Bow_L','hand_l',root+'Bow'),attachment(archer_sequence,'Arrow_Holder_01','spine_03',root+'Holder_Arrow')])
for profile in [saber,archer]:
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
unreal.log('PACK_WEAPONS_CONFIGURED')
