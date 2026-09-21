"""检查 fork 后的模块是否真的编译成了"以粒子为枢轴"，并从资产里读回生成的 HLSL。

    python Scripts/InspectForkedModule.py
"""
import re
from pathlib import Path

import unreal

FORKED = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
ORIGINAL = '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic'

for label, path in (('original', ORIGINAL), ('forked', FORKED)):
    module = unreal.load_asset(path)
    unreal.log('[Fork] === {} -> {}'.format(label, module.get_path_name() if module else 'MISSING'))
    if not module:
        continue
    asset_file = Path(unreal.Paths.project_content_dir()).parent / (path.replace('/Game/', 'Content/') + '.uasset')
    if not asset_file.exists():
        unreal.log('[Fork]   file missing: {}'.format(asset_file))
        continue
    text = asset_file.read_text(errors='ignore')
    # 找 ViewRayToEmitterPlane_Static 的调用点，看第一个/第二个实参是什么
    for match in re.finditer(r'ViewRayToEmitterPlane_Static_Emitter_Func_?\(([^;]{0,400})\)', text):
        args = match.group(1)
        if 'Result' not in args and 'Context' not in args:
            continue
        unreal.log('[Fork]   call: {}'.format(args[:300].replace('\n', ' ')))
    for token in ('Local.WriteParticlesToGridBasic.OwnerPosition',
                  'Local.WriteParticlesToGridBasic.ParticleWorldPosition'):
        unreal.log('[Fork]   uses {} x{}'.format(token, text.count(token)))
unreal.log('[Fork] DONE')
