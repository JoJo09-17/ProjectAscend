"""把 User.BonfireOffset 接到发射器的位置偏移上，让写入位置可以被外部驱动。

    python Scripts/RunEditorPython.py Scripts/WireBonfireOffset.py

动作读 Saved/BonfireWire.txt：wire | status
"""
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
PARAMETER = 'User.BonfireOffset'

action = Path(unreal.Paths.project_saved_dir(), 'BonfireWire.txt').read_text().strip()
library = unreal.EditorAssetLibrary
report = {'action': action}

system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report['has_parameter'] = unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, PARAMETER)

if action == 'wire':
    report['ensured'] = unreal.AscendEnergyEditorLibrary.ensure_vector_user_parameter(
        system, PARAMETER, unreal.Vector(0.0, 0.0, 0.0))
    # Grid2D_CreateUnitToWorldTransform.Offset 是真正的节点引脚（其它模块的输入是栈内动态引脚），
    # 它定义 grid 的 UV 坐标系锚点。把它从 Owner.Position 改到用户参数 = 坐标系不再跟着发射器走。
    report['Grid2D::Offset'] = unreal.AscendEnergyEditorLibrary.drive_module_input_from_user_parameter(
        system, 'Grid2D_CreateUnitToWorldTransform', 'Offset', PARAMETER)
    for function_name, pin in (('InitializeParticle', 'Position Offset'),
                               ('OffsetPosition', 'Position Offset'),
                               ('SphereLocation', 'Sphere Origin')):
        report['{}::{}'.format(function_name, pin)] = (
            unreal.AscendEnergyEditorLibrary.drive_module_input_from_user_parameter(
                system, function_name, pin, PARAMETER))
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_WIRE DONE')
