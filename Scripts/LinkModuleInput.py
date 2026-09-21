"""把一个真实存在的模块输入 Link 到参数（不新建任何节点，避免编译期崩溃）。

    python Scripts/LinkModuleInput.py

动作读 Saved/BonfireLink.txt：
    link <emitterSystem> <functionName> <inputPin> <paramName> [type] | status
"""
from pathlib import Path

import unreal

action = Path(unreal.Paths.project_saved_dir(), 'BonfireLink.txt').read_text().strip()
parts = action.split()
verb = parts[0] if parts else 'status'
library = unreal.EditorAssetLibrary
api = unreal.AscendEnergyEditorLibrary
report = {'action': action}

if verb == 'link':
    system_path, function_name, pin, parameter = parts[1], parts[2], parts[3], parts[4]
    input_type = parts[5] if len(parts) > 5 else 'vec3'
    system = unreal.load_asset(system_path)
    if not system:
        raise RuntimeError('system missing: ' + system_path)
    if parameter.startswith('User.'):
        report['ensured'] = api.ensure_vector_user_parameter(
            system, parameter, unreal.Vector(0.0, 0.0, 0.0))
    # 在整台系统上找同名调用节点（发射器内嵌的也算）
    report['linked'] = api.link_module_input_to_parameter(
        system, function_name, pin, input_type, parameter)
    report['saved'] = library.save_loaded_asset(system, only_if_is_dirty=False)

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('BONFIRE_LINK DONE')
