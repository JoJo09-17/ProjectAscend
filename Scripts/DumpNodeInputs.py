"""dump 指定模块节点的全部输入引脚及其来源/默认值。

    python Scripts/RunEditorPython.py Scripts/DumpNodeInputs.py

配置文件 Saved/BonfireNode.txt，一行一个：
    <systemPath>
    <emitterName>
    <moduleName>
"""
import json
from pathlib import Path

import unreal

cfg = Path(unreal.Paths.project_saved_dir(), 'BonfireNode.txt')
raw = cfg.read_text().strip().splitlines() if cfg.exists() else []
raw = [r.strip() for r in raw if r.strip()]
target = raw[0] if len(raw) > 0 else \
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1'
emitter_filter = raw[1] if len(raw) > 1 else 'HiddenParticlesUsedAsNinjaInput_0'
node_filter = raw[2] if len(raw) > 2 else 'SkeletalMeshLocation'

system = unreal.load_asset(target)
if not system:
    raise RuntimeError('system missing: ' + target)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)

report = {'target': target, 'emitter': emitter_filter, 'node': node_filter, 'found': []}
current_label = None
current_node = None
for line in lines:
    stripped = line.rstrip()
    if stripped.startswith('[') and '] nodes=' in stripped:
        current_label = stripped.split(']')[0].lstrip('[')
        current_node = None
        continue
    body = stripped.strip()
    if not body:
        continue
    if body.startswith('in '):
        if current_node and node_filter.lower() in current_node.lower():
            report['found'].append({'graph': current_label, 'input': body[3:]})
        continue
    # 任何非 "in" 行都是一条新的节点头
    current_node = body

report['graphs'] = sorted({e['graph'] for e in report['found']})
report['input_count'] = len(report['found'])

Path(unreal.Paths.project_saved_dir(), 'BonfireNode.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_NODE ' + json.dumps(report, ensure_ascii=False))
