"""Measure the authored dodge travel in the pack's own clips (root and pelvis)."""
import unreal, json
from pathlib import Path

SRC = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence/05_Dodge/01_Dodge'
NAMES = ['Dodge_Front_Seq', 'Dodge_Front_R_45_Seq', 'Dodge_R_Seq', 'Dodge_Back_R_45_Seq',
         'Dodge_Back_Seq', 'Dodge_Back_L_45_Seq', 'Dodge_L_Seq', 'Dodge_Front_L_45_Seq']
report = {}
for name in NAMES:
    asset = unreal.load_asset(f'{SRC}/{name}')
    row = {'loaded': asset is not None}
    if asset:
        length = asset.get_play_length()
        row['length'] = round(length, 3)
        row['root_motion'] = asset.get_editor_property('enable_root_motion')
        for bone in ('root', 'pelvis'):
            start = unreal.AnimationLibrary.get_bone_pose_for_time(asset, bone, 0.0, False).translation
            end = unreal.AnimationLibrary.get_bone_pose_for_time(asset, bone, length, False).translation
            row[bone + '_travel_cm'] = round(((end.x - start.x) ** 2 + (end.y - start.y) ** 2) ** .5, 1)
            row[bone + '_end'] = [round(end.x, 1), round(end.y, 1), round(end.z, 1)]
    report[name] = row

Path(unreal.Paths.project_saved_dir(), 'FighterAuthoredDodge.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_AUTHORED_DODGE_DONE')
