"""对比 NS_Bonfire 与 NS_Bonfire1：用户参数、发射器名、以及写模块的调用参数。

    python Scripts/RunEditorPython.py Scripts/CompareBonfireSystems.py
"""
import re
from pathlib import Path

import unreal

SYSTEMS = {
    'NS_Bonfire': '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire',
    'NS_Bonfire1': '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1',
    'NS_Bonfire_PanelSpace': '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire_PanelSpace',
}

report = {}
for label, path in SYSTEMS.items():
    system = unreal.load_asset(path)
    if not system:
        report[label] = 'MISSING'
        continue
    entry = {'emitters': unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)}
    entry['user_params'] = sorted(str(n) for n in
                                  unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(system))
    # 发射器句柄名从资产的 HLSL 文本里读（图不对脚本开放）
    asset_file = Path(unreal.Paths.project_content_dir()).parent / (path.replace('/Game/', 'Content/') + '.uasset')
    if asset_file.exists():
        text = asset_file.read_text(errors='ignore')
        entry['emitter_names'] = sorted(set(re.findall(r'(?:__INTERNAL__\.)?([A-Za-z_][A-Za-z0-9_]*?)\.CameraQuery\b', text)))
        entry['has_visualized'] = 'VisualizedParticles' in text
        entry['constant_prefixes'] = sorted(set(re.findall(r'Constants\.([A-Za-z_][A-Za-z0-9_]*)\.', text)))[:12]
    report[label] = entry

for label in sorted(report):
    entry = report[label]
    print('=== {}'.format(label))
    if isinstance(entry, str):
        print('   {}'.format(entry))
        continue
    for key in sorted(entry):
        print('   {}={}'.format(key, entry[key]))
unreal.log('COMPARE_SYSTEMS DONE')
