"""Compare the Fighter pack skeleton with the project Manny skeleton before retargeting."""
import unreal, json
from pathlib import Path

fighter_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
target_mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
report = {}


def bone_names(mesh):
    skeleton = mesh.get_editor_property('skeleton')
    try:
        tree = skeleton.get_editor_property('bone_tree')
        return [str(node.get_editor_property('name')) for node in tree]
    except Exception as error:
        return [f'<{type(error).__name__}: {error}>']


fighter_bones = bone_names(fighter_mesh)
target_bones = bone_names(target_mesh)
report['fighter_count'] = len(fighter_bones)
report['target_count'] = len(target_bones)
report['fighter_bones'] = fighter_bones
report['missing_in_fighter'] = [b for b in target_bones if b not in fighter_bones]
report['extra_in_fighter'] = [b for b in fighter_bones if b not in target_bones]

rig = unreal.load_asset('/Game/Combat/Melee/Rigs/IKR_Manny')
controller = unreal.IKRigController.get_controller(rig)
report['ikrig_api'] = sorted(n for n in dir(controller) if 'chain' in n.lower() or 'auto' in n.lower() or 'mesh' in n.lower())
Path(unreal.Paths.project_saved_dir(), 'FighterSkeletonCompare.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_SKELETON_COMPARE_DONE')
