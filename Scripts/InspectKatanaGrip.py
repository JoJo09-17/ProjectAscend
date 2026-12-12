"""Measure Katana weapon and sheath bones relative to reusable Manny bones."""
import json
from pathlib import Path
import unreal

base = '/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02'
sources = [base + '/02_Combo_Attack_02/AS_Combo_Attack_02_01_V02_Seq',
           base + '/05_Combo_Attack_05/AS_Combo_Attack_05_01_V02_Seq']
report = []
for path in sources:
    sequence = unreal.load_asset(path)
    assert sequence
    for fraction in (0, .2, .5, .8):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(
            sequence, sequence.get_play_length() * fraction, unreal.AnimPoseEvaluationOptions())
        row = {'sequence': sequence.get_name(), 'fraction': fraction}
        for label, child, parent in [('sword', 'Katana_weapon_01', 'hand_r'),
                                     ('sheath_pelvis', 'Katana_sheath_01', 'pelvis'),
                                     ('sheath_spine', 'Katana_sheath_01', 'spine_01')]:
            child_pose = unreal.AnimPoseExtensions.get_bone_pose(pose, child, unreal.AnimPoseSpaces.WORLD)
            parent_pose = unreal.AnimPoseExtensions.get_bone_pose(pose, parent, unreal.AnimPoseSpaces.WORLD)
            relative = unreal.MathLibrary.make_relative_transform(child_pose, parent_pose)
            rotation = relative.rotation.rotator()
            row[label] = {'location': [round(x, 3) for x in
                                       (relative.translation.x, relative.translation.y, relative.translation.z)],
                          'rotation': [round(x, 3) for x in (rotation.pitch, rotation.yaw, rotation.roll)]}
        report.append(row)
Path(unreal.Paths.project_saved_dir(), 'KatanaGripInspection.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_GRIP_INSPECTED')
