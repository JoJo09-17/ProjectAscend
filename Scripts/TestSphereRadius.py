"""受控实验：改发射器的 SphereLocation 半径，看写入重心是否移动。

    python Scripts/TestSphereRadius.py

如果半径（= 粒子生成范围）能移动重心，说明"粒子位置 → 写入位置"这条链路是通的，
那么问题就只在"怎么把外部值喂进粒子位置"；如果连半径都不影响，说明写入读的不是这些粒子。
"""
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
action = Path(unreal.Paths.project_saved_dir(), 'BonfireRadius.txt').read_text().strip()
parts = action.split()
api = unreal.AscendEnergyEditorLibrary
library = unreal.EditorAssetLibrary

system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report = {'action': action}
if len(parts) >= 2 and parts[0] == 'set':
    emitter = parts[1]
    value = parts[2]
    report['radius'] = api.set_module_input_on_system(system, 'SphereLocation', 'Sphere Radius', value)
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_RADIUS DONE')
