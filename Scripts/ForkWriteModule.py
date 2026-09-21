"""把 WriteParticlesToGridBasic fork 成面板空间版本，并建一个只含新发射器的系统。

    python Scripts/RunEditorPython.py Scripts/ForkWriteModule.py

动作读 Saved/BonfireFork.txt：fork | status
"""
from pathlib import Path

import unreal

SOURCE_MODULE = '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic'
SOURCE_EMITTER = '/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic'
SOURCE_SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
FORK_FOLDER = '/Game/FluidNinjaLive/PanelSpace'
MODULE_NAME = 'WriteParticlesToGridBasic_PanelSpace'
EMITTER_NAME = 'NE_ParticleCaptureBasic_PanelSpace'
SYSTEM_NAME = 'NS_Bonfire_PanelSpace'

action = Path(unreal.Paths.project_saved_dir(), 'BonfireFork.txt').read_text().strip()
library = unreal.EditorAssetLibrary
report = {'action': action}

if not library.does_directory_exist(FORK_FOLDER):
    library.make_directory(FORK_FOLDER)

module_path = '{}/{}'.format(FORK_FOLDER, MODULE_NAME)
emitter_path = '{}/{}'.format(FORK_FOLDER, EMITTER_NAME)
system_path = '{}/{}'.format(FORK_FOLDER, SYSTEM_NAME)

if action == 'fork':
    # 1) 模块 fork：把投影平面枢轴从 Engine.Owner.Position 改到粒子世界位置
    if library.does_asset_exist(module_path):
        library.delete_asset(module_path)
    module = unreal.AscendEnergyEditorLibrary.fork_write_particles_to_grid_basic(
        SOURCE_MODULE, FORK_FOLDER, MODULE_NAME)
    report['module'] = module.get_path_name() if module else 'FAILED'
    if not module:
        raise RuntimeError('module fork failed')
    library.save_loaded_asset(module, only_if_is_dirty=False)

    # 2) 发射器 fork：把 WriteParticlesToGridBasic 调用节点指向新模块
    if library.does_asset_exist(emitter_path):
        library.delete_asset(emitter_path)
    emitter = unreal.AscendEnergyEditorLibrary.fork_emitter_with_write_module(
        SOURCE_EMITTER, module_path, FORK_FOLDER, EMITTER_NAME)
    report['emitter'] = emitter.get_path_name() if emitter else 'FAILED'
    if not emitter:
        raise RuntimeError('emitter fork failed')
    library.save_loaded_asset(emitter, only_if_is_dirty=False)

    # 3) 系统：复制原系统后追加新发射器（复制体会保留原发射器句柄，所以显式再加一个）
    if library.does_asset_exist(system_path):
        library.delete_asset(system_path)
    system = unreal.AscendEnergyEditorLibrary.fork_system_with_emitter(
        SOURCE_SYSTEM, FORK_FOLDER, SYSTEM_NAME)
    report['system'] = system.get_path_name() if system else 'FAILED'
    if not system:
        raise RuntimeError('system fork failed')
    report['system_emitters_before'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
    report['added'] = unreal.AscendEnergyEditorLibrary.add_emitter_asset_to_system(system, emitter)
    report['system_emitters_after'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
    library.save_loaded_asset(system, only_if_is_dirty=False)

if library.does_asset_exist(module_path):
    module = unreal.load_asset(module_path)
    lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module)
    for line in lines:
        if 'in EmitterLocation' in line or 'in PlaneNormal <-' in line or 'in ViewRay <-' in line:
            report.setdefault('module_pins', []).append(line.strip())

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_FORK DONE')
