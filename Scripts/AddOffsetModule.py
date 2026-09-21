"""给发射器加一个由 User.BonfireOffset 驱动的 OffsetPosition 模块。

    python Scripts/RunEditorPython.py Scripts/AddOffsetModule.py

动作读 Saved/BonfireAddMod.txt：add | status
"""
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
MODULE = '/Niagara/Modules/Update/Position/OffsetPosition'
# 目标发射器从环境变量取，方便逐个试（写入者 CompletelyEmpty 自己没有粒子）
import os
EMITTER = os.environ.get('BONFIRE_EMITTER', 'VisualizedParticles')
PARAMETER = 'User.BonfireOffset'

action = Path(unreal.Paths.project_saved_dir(), 'BonfireAddMod.txt').read_text().strip()
library = unreal.EditorAssetLibrary
report = {'action': action}

system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

if action == 'add':
    report['ensured'] = unreal.AscendEnergyEditorLibrary.ensure_vector_user_parameter(
        system, PARAMETER, unreal.Vector(0.0, 0.0, 0.0))
    report['added'] = unreal.AscendEnergyEditorLibrary.add_update_module_driven_by_user_parameter(
        system, EMITTER, MODULE, 'Position Offset', 'vec3', PARAMETER)
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

report['has_parameter'] = unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(
    system, PARAMETER)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_ADD_MOD DONE')
