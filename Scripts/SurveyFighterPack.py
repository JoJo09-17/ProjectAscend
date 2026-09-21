"""Survey the Fighter pack: skeleton, key sequences, and retarget compatibility."""
import unreal, json
from pathlib import Path

root = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
report = {}
source_mesh = unreal.load_asset(root + '/../Mannequin/Character/Mesh/SK_Mannequin')
if not source_mesh:
    source_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
report['fighter_mesh'] = source_mesh.get_path_name() if source_mesh else None
report['fighter_skeleton'] = source_mesh.get_editor_property('skeleton').get_path_name() if source_mesh else None

sword_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequins/Character/Meshes/SKM_Manny')
report['sword_mesh'] = sword_mesh.get_path_name() if sword_mesh else None
report['sword_skeleton'] = sword_mesh.get_editor_property('skeleton').get_path_name() if sword_mesh else None
report['same_skeleton'] = bool(source_mesh and sword_mesh and
                               source_mesh.get_editor_property('skeleton') == sword_mesh.get_editor_property('skeleton'))
report['retargeter'] = unreal.load_asset('/Game/Combat/Melee/Rigs/RTG_Sword_Manny') is not None
report['target_skeleton'] = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple').get_editor_property('skeleton').get_path_name()

# Key clips the Fighter profile needs, with their skeletons and lengths.
keys = {
    'idle': '/01_Idle/Idle_Seq',
    'idle_combat': '/01_Idle/Idle_Combat_Seq',
    'idle_to_combat': '/01_Idle/Idle_to_Idle_Combat_Seq',
    'combat_to_idle': '/01_Idle/Idle_Combat_to_Idle_Seq',
    'walk_f': '/02_Walk/02_Walk_IP/01_Walk_F_0_IP/Walk_F_0_Loop_IP_Seq',
    'walk_f_rm': '/02_Walk/01_Walk_RM/01_Walk_F_0_RM/Walk_F_0_Loop_RM_Seq',
    'run_f_ip': '/03_Run/02_Run_IP/01_Run/01_Run_F_0_IP/Run_F_0_Loop_IP_Seq',
    'run_faster_ip': '/03_Run/02_Run_IP/02_Run_Combat/11_Run_Fast_IP/Run_Fast_Loop_IP_Seq',
    'dodge_front': '/05_Dodge/01_Dodge/Dodge_Front_Seq',
    'dodge_back': '/05_Dodge/01_Dodge/Dodge_Back_Seq',
    'dodge_left': '/05_Dodge/01_Dodge/Dodge_L_Seq',
    'dodge_right': '/05_Dodge/01_Dodge/Dodge_R_Seq',
    'dodge_to_run_f': '/05_Dodge/03_Dodge_to_Run/Dodge_to_Run_F_Seq',
    'combo5_1': '/20_Combo_05/combo_05-1_Seq',
    'combo5_4': '/20_Combo_05/combo_05-4_Seq',
    'combo2_1': '/09_Combo_02/Combo_02-1_Seq',
    'combo2_4': '/09_Combo_02/Combo_02-4_Seq',
    'hit_front': '/07_Hit/Hit_F_Seq',
    'hit_back': '/07_Hit/Hit_B_Seq',
    'hit_left': '/07_Hit/Hit_L_Seq',
    'hit_right': '/07_Hit/Hit_R_Seq',
}
report['clips'] = {}
for name, relative in keys.items():
    asset = unreal.load_asset(root + relative)
    if not asset:
        report['clips'][name] = None
        continue
    report['clips'][name] = {
        'path': asset.get_path_name(),
        'length': round(asset.get_play_length(), 3),
        'skeleton': asset.get_editor_property('skeleton').get_name(),
    }

# Count the locomotion families so the setup script can mirror the Saber/Archer layout.
counts = {}
for folder, label in [('02_Walk/02_Walk_IP', 'walk_ip'), ('03_Run/02_Run_IP/01_Run', 'run_ip'),
                      ('02_Walk/03_Walk_Combat_RM', 'walk_combat_rm'), ('03_Run/01_Run_RM', 'run_rm'),
                      ('05_Dodge/01_Dodge', 'dodge'), ('05_Dodge/03_Dodge_to_Run', 'dodge_to_run')]:
    found = unreal.EditorAssetLibrary.list_assets(root + '/' + folder, recursive=True, include_folder=False)
    counts[label] = len(found)
report['folder_counts'] = counts

Path(unreal.Paths.project_saved_dir(), 'FighterPackSurvey.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_PACK_SURVEY_DONE')
