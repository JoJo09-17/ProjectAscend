"""测试链路：打开 InitializeParticle 的 UsePositionOffset 并给一个常量偏移，看粒子是否真的移动。

    python Scripts/RunEditorPython.py Scripts/TestPositionOffset.py

动作读 Saved/BonfirePosTest.txt：dump | on <x> <y> <z> | off
"""
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
action = Path(unreal.Paths.project_saved_dir(), 'BonfirePosTest.txt').read_text().strip()
parts = action.split()
verb = parts[0] if parts else 'dump'

library = unreal.EditorAssetLibrary
system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report = {'action': action}
api = unreal.AscendEnergyEditorLibrary

if verb == 'on':
    value = '{} {} {}'.format(parts[1], parts[2], parts[3]) if len(parts) >= 4 else '100 0 0'
    report['use_offset'] = api.set_module_input_on_system(
        system, 'InitializeParticle', 'UsePositionOffset', 'true')
    report['position_offset'] = api.set_module_input_on_system(
        system, 'InitializeParticle', 'Position Offset', value)
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)
elif verb == 'off':
    report['use_offset'] = api.set_module_input_on_system(
        system, 'InitializeParticle', 'UsePositionOffset', 'false')
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_POSTEST DONE')
