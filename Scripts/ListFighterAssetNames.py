"""List the exact Fighter asset names per family so setup scripts can address them."""
import unreal, json
from pathlib import Path

root = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
folders = {
    'idle': '/01_Idle',
    'walk_ip': '/02_Walk/02_Walk_IP',
    'walk_rm': '/02_Walk/01_Walk_RM',
    'walk_combat_ip': '/02_Walk/04_Walk_Combat_IP',
    'run_ip': '/03_Run/02_Run_IP/01_Run',
    'run_combat_ip': '/03_Run/02_Run_IP/02_Run_Combat',
    'run_rm': '/03_Run/01_Run_RM',
    'jump': '/04_Jump/01_Jump',
    'dodge': '/05_Dodge/01_Dodge',
    'dodge_to_run': '/05_Dodge/03_Dodge_to_Run',
    'hit': '/07_Hit',
    'combo_02': '/09_Combo_02',
    'combo_05': '/20_Combo_05',
}
report = {}
for label, folder in folders.items():
    names = [path.split('/')[-1].split('.')[0]
             for path in unreal.EditorAssetLibrary.list_assets(root + folder, recursive=True, include_folder=False)]
    report[label] = sorted(names)
Path(unreal.Paths.project_saved_dir(), 'FighterAssetNames.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_ASSET_NAMES_DONE')
