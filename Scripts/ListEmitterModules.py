"""列出每个发射器的模块栈（NiagaraNodeFunctionCall），找决定粒子位置的模块。

    python Scripts/RunEditorPython.py Scripts/ListEmitterModules.py

路径读 Saved/BonfireTrace.txt（只读）。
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

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)

graphs = {}
current = None
for line in lines:
    stripped = line.rstrip()
    if stripped.startswith('[') and '] nodes=' in stripped:
        current = stripped.split(']')[0].lstrip('[')
        graphs[current] = {'nodes': stripped.split('nodes=')[1], 'modules': [], 'inputs': []}
        continue
    if current is None:
        continue
    body = stripped.strip()
    if body.startswith("NiagaraNodeFunctionCall '"):
        name = body.split("'")[1]
        graphs[current]['modules'].append(name)
    elif body.startswith('in '):
        graphs[current]['inputs'].append(body[3:])

# 按发射器归并
emitters = {}
for label, info in graphs.items():
    emitter = label.split('/')[0]
    entry = emitters.setdefault(emitter, {'modules': {}, 'module_order': []})
    entry['modules'][label] = info['modules']
    for name in info['modules']:
        if name not in entry['module_order']:
            entry['module_order'].append(name)

report = {'target': target, 'emitters': {}, 'graphs': len(graphs)}
POSITION_HINT = ('position', 'location', 'offset', 'transform', 'sphere', 'box',
                 'addvelocity', 'gravity', 'solve', 'staticmesh', 'sample')
for emitter, entry in emitters.items():
    hints = [m for m in entry['module_order']
             if any(h in m.lower() for h in POSITION_HINT)]
    report['emitters'][emitter] = {
        'module_count': len(entry['module_order']),
        'modules': entry['module_order'],
        'position_related': hints,
    }

Path(unreal.Paths.project_saved_dir(), 'BonfireModules.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_MODULES ' + json.dumps(report, ensure_ascii=False))
