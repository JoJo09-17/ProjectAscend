"""查清 WriteParticlesToGridBasic.AttributeReader 绑到哪个发射器的粒子。

    python Scripts/RunEditorPython.py Scripts/TraceAttributeReader.py

路径读 Saved/BonfireTrace.txt（只读，不改任何资产）。
"""
import json
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireTrace.txt')
target = action_file.read_text().strip() if action_file.exists() else \
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1'

system = unreal.load_asset(target)
if not system:
    raise RuntimeError('system missing: ' + target)

report = {'target': target}
lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
report['graph_lines'] = len(lines)
report['emitter_count'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)

# 每个 <发射器>/<脚本> 分组下，找 AttributeReader / ParticleRead 相关行
current = '?'
interesting = []
emitters = set()
for line in lines:
    stripped = line.strip()
    if stripped.startswith('[') and '] nodes=' in stripped:
        current = stripped.split(']')[0] + ']'
        if '/' in current:
            emitters.add(current.split('/')[0].lstrip('['))
    low = stripped.lower()
    if any(k in low for k in ('attributereader', 'particleread', 'emittername',
                              'sourceemitter', 'uniqueemittername')):
        interesting.append({'graph': current, 'line': stripped[:220]})

report['emitters_seen'] = sorted(emitters)
report['matches'] = interesting[:80]
report['match_count'] = len(interesting)

Path(unreal.Paths.project_saved_dir(), 'BonfireTrace.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_TRACE ' + json.dumps(report, ensure_ascii=False))
