"""让 fork 模块的写入世界坐标直接来自 User.BonfireWorldPos，不再依赖粒子位置。

    python Scripts/DriveWritePosition.py

动作读 Saved/BonfireDrive.txt：ensure | drive | status
"""
from pathlib import Path

import unreal

MODULE = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
PARAMETER = 'User.BonfireWorldPos'

action = Path(unreal.Paths.project_saved_dir(), 'BonfireDrive.txt').read_text().strip()
library = unreal.EditorAssetLibrary
api = unreal.AscendEnergyEditorLibrary
report = {'action': action}

module = unreal.load_asset(MODULE)
if not module:
    raise RuntimeError('module missing: ' + MODULE)
system = unreal.load_asset(SYSTEM)

if action == 'ensure':
    # 系统上先登记参数（组件才能喂）
    if system:
        report['ensured'] = api.ensure_vector_user_parameter(
            system, PARAMETER, unreal.Vector(0.0, 0.0, 0.0))
    # 用"复制现有 getter 改名"的方式造节点：直接让引擎凭空创建会崩编辑器
    for template in ('Module.FixedPlaneNormal', 'Module.MaxGridRadius', 'Module.GradientScale'):
        key = 'clone_{}'.format(template)
        report[key] = api.clone_parameter_getter(module, template, PARAMETER)
        if report[key]:
            break
    report['saved_module'] = library.save_loaded_asset(module, only_if_is_dirty=False)
elif action == 'drive':
    report['rewired'] = api.drive_write_world_position_from_user_parameter(module, PARAMETER)
    report['saved_module'] = library.save_loaded_asset(module, only_if_is_dirty=False)
    if system:
        report['saved_system'] = library.save_loaded_asset(system, only_if_is_dirty=False)

if system:
    report['has_parameter'] = api.has_niagara_user_parameter(system, PARAMETER)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_DRIVE DONE')
