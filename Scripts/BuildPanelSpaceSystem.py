"""建面板空间系统并报告写入调用节点的解析状态。

    python Scripts/RunEditorPython.py Scripts/BuildPanelSpaceSystem.py
"""
import unreal

SOURCE_MODULE = '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic'
BASE_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1'
FORK_FOLDER = '/Game/FluidNinjaLive/PanelSpace'
MODULE_NAME = 'WriteParticlesToGridBasic_PanelSpace'
SYSTEM_NAME = 'NS_Bonfire1_PanelSpace'

library = unreal.EditorAssetLibrary
report = {}

if not library.does_directory_exist(FORK_FOLDER):
    library.make_directory(FORK_FOLDER)

module_path = '{}/{}'.format(FORK_FOLDER, MODULE_NAME)
system_path = '{}/{}'.format(FORK_FOLDER, SYSTEM_NAME)

# 1) fork 模块：投影平面枢轴从 OwnerPosition 改到粒子世界位置
if library.does_asset_exist(module_path):
    library.delete_asset(module_path)
module = unreal.AscendEnergyEditorLibrary.fork_write_particles_to_grid_basic(
    SOURCE_MODULE, FORK_FOLDER, MODULE_NAME)
if not module:
    raise RuntimeError('module fork failed')
library.save_loaded_asset(module, only_if_is_dirty=False)
report['module'] = module.get_path_name()

# 2) 以能写入的 NS_Bonfire1 为底座复制系统
if library.does_asset_exist(system_path):
    library.delete_asset(system_path)
system = unreal.AscendEnergyEditorLibrary.fork_system_with_emitter(
    BASE_SYSTEM, FORK_FOLDER, SYSTEM_NAME)
if not system:
    raise RuntimeError('system fork failed')
report['system'] = system.get_path_name()

report['describe_before'] = list(
    unreal.AscendEnergyEditorLibrary.describe_system_write_calls(system))
report['repointed'] = unreal.AscendEnergyEditorLibrary.retarget_system_write_module(system, module_path)
report['describe_after'] = list(
    unreal.AscendEnergyEditorLibrary.describe_system_write_calls(system))
report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

for key in sorted(report):
    value = report[key]
    if isinstance(value, list):
        print('--- {}'.format(key))
        for line in value:
            print('    {}'.format(line))
    else:
        print('{}={}'.format(key, value))
unreal.log('PANEL_SPACE_SYSTEM_DONE')
