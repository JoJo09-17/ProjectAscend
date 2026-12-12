"""Equip the imported Katana sword on Saber and align its blade damage volume."""
import json
from pathlib import Path
import unreal

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
sword = unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequin_UE4/Character/Mesh/Katana_sword')
sequence = unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/02_Combo_Attack_02/AS_Combo_Attack_02_01_V02_Seq')
assert profile and isinstance(sword, unreal.StaticMesh) and sequence

# In the purchased pack, the sword has an identity preview attachment on its
# dedicated Katana_weapon_01 bone. Project Manny lacks that extra bone, so
# reproduce its rest-pose transform relative to the shared hand_r bone.
pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, 0, unreal.AnimPoseEvaluationOptions())
weapon_pose = unreal.AnimPoseExtensions.get_bone_pose(pose, 'Katana_weapon_01', unreal.AnimPoseSpaces.WORLD)
hand_pose = unreal.AnimPoseExtensions.get_bone_pose(pose, 'hand_r', unreal.AnimPoseSpaces.WORLD)
grip = unreal.MathLibrary.make_relative_transform(weapon_pose, hand_pose)
assert grip.translation.length() < 25, grip

attachment = unreal.AscendWeaponAttachment()
attachment.set_editor_property('static_mesh', sword)
attachment.set_editor_property('bone', 'hand_r')
attachment.set_editor_property('offset', grip)

# The Katana mesh is authored along local +Z, with its hilt below zero and tip
# near +105 cm. Trace from the guard to just before the tip in that axis.
bounds = sword.get_bounds()
tip = bounds.origin.z + bounds.box_extent.z
assert 95 < tip < 115, tip
profile.modify()
profile.set_editor_property('weapon_attachments', [attachment])
profile.set_editor_property('blade_base_offset', unreal.Vector(0, 0, 0))
profile.set_editor_property('blade_rotation', unreal.Rotator(pitch=90, yaw=0, roll=0))
profile.set_editor_property('blade_length', 100.0)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)

saved = profile.get_editor_property('weapon_attachments')
assert len(saved) == 1 and saved[0].get_editor_property('static_mesh') == sword
assert str(saved[0].get_editor_property('bone')) == 'hand_r'
assert abs(profile.get_editor_property('blade_length') - 100.0) < .01
report = {'profile': profile.get_path_name(), 'sword': sword.get_path_name(),
          'bone': 'hand_r', 'grip_location': [grip.translation.x, grip.translation.y, grip.translation.z],
          'grip_rotation': str(grip.rotation.rotator()), 'blade_length': profile.get_editor_property('blade_length'),
          'mesh_tip_z': tip}
Path(unreal.Paths.project_saved_dir(), 'KatanaSaberWeaponSetup.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_SABER_WEAPON_CONFIGURED')
