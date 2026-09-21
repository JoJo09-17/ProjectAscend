"""在 fork 上试写模块矢量输入（rapid iteration），验证通道。不存盘。

    python Scripts/RunEditorPython.py Scripts/TryPositionOffset.py

读 Saved/BonfireOffsetTry.txt：每行 "<ModuleNameContains>|<InputName>|<X=.. Y=.. Z=..>"
"""
import json
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
cfg = Path(unreal.Paths.project_saved_dir(), 'BonfireOffsetTry.txt')
raw = cfg.read_text().strip().splitlines() if cfg.exists() else []
# 第一行若是 /Game/ 开头就当系统路径
if raw and raw[0].strip().startswith('/Game/'):
    SYSTEM = raw[0].strip()
    raw = raw[1:]
tries = []
for line in raw:
    line = line.strip()
    if not line:
        continue
    parts = line.split('|')
    if len(parts) == 3:
        tries.append((parts[0], parts[1], parts[2]))

system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report = {'system': SYSTEM, 'tries': []}
for module, input_name, value in tries:
    written = unreal.AscendEnergyEditorLibrary.set_module_input_on_system(
        system, module, input_name, value)
    report['tries'].append({'module': module, 'input': input_name,
                            'value': value, 'written': written})

report['package_dirty'] = unreal.EditorAssetLibrary.does_asset_exist(SYSTEM)
# 故意不保存：只改内存，验证完丢弃
report['saved'] = False

Path(unreal.Paths.project_saved_dir(), 'BonfireOffsetTry.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_OFFSETTRY ' + json.dumps(report, ensure_ascii=False))
