"""Verify persisted Saber weapon mesh, grip, blade trace, and combo references."""
import json
import math
from pathlib import Path
import unreal

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
sword = unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequin_UE4/Character/Mesh/Katana_sword')
sequence = unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/02_Combo_Attack_02/AS_Combo_Attack_02_01_V02_Seq')
assert profile and sword and sequence
items = profile.get_editor_property('weapon_attachments')
assert len(items) == 1 and items[0].get_editor_property('static_mesh') == sword
assert str(items[0].get_editor_property('bone')) == 'hand_r'
assert not items[0].get_editor_property('skeletal_mesh')

pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, 0, unreal.AnimPoseEvaluationOptions())
weapon = unreal.AnimPoseExtensions.get_bone_pose(pose, 'Katana_weapon_01', unreal.AnimPoseSpaces.WORLD)
hand = unreal.AnimPoseExtensions.get_bone_pose(pose, 'hand_r', unreal.AnimPoseSpaces.WORLD)
expected = unreal.MathLibrary.make_relative_transform(weapon, hand)
actual = items[0].get_editor_property('offset')
position_error = (actual.translation - expected.translation).length()
dot = abs(sum(getattr(actual.rotation, axis) * getattr(expected.rotation, axis)
              for axis in ('x', 'y', 'z', 'w')))
rotation_error = math.degrees(2 * math.acos(min(1.0, dot)))
assert position_error < .1 and rotation_error < 1, (position_error, rotation_error)

direction = unreal.MathLibrary.get_forward_vector(profile.get_editor_property('blade_rotation'))
assert direction.z > .99, direction
bounds = sword.get_bounds()
tip = bounds.origin.z + bounds.box_extent.z
length = profile.get_editor_property('blade_length')
assert 90 <= length <= tip
base = profile.get_editor_property('blade_base_offset')
assert base.length() < .01
for chain, name in [('light_attacks', 'Light01'), ('heavy_attacks', 'Heavy')]:
    stages = profile.get_editor_property(chain)
    assert len(stages) == 4
    for index, stage in enumerate(stages, 1):
        montage = stage.get_editor_property('montage')
        assert montage and montage.get_name() == f'AM_Manny_Saber_KatanaV02_{name}_{index:02d}'

report = {'status': 'passed', 'profile': profile.get_path_name(), 'weapon': sword.get_path_name(),
          'grip_position_error_cm': position_error, 'grip_rotation_error_deg': rotation_error,
          'blade_length_cm': length, 'mesh_tip_cm': tip,
          'blade_axis': [direction.x, direction.y, direction.z]}
Path(unreal.Paths.project_saved_dir(), 'KatanaSaberWeaponVerification.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_SABER_WEAPON_VERIFIED')
