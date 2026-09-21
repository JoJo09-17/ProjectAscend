"""Read-only survey of the original FluidNinja Blueprint assets (structure, not values)."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'
report = {}


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return default if default is not None else f'<{type(exc).__name__}: {exc}>'


def asset_class(path):
    data = unreal.EditorAssetLibrary.find_asset_data(path)
    if not data:
        return None
    cls = safe(lambda: data.get_editor_property('asset_class_path'))
    return safe(lambda: str(cls.asset_name), None) or safe(lambda: str(data.asset_class), None)


def graph_scale(graphs):
    if isinstance(graphs, str) or graphs is None:
        return graphs
    out = []
    for g in graphs:
        nodes = safe(lambda g=g: g.get_editor_property('Nodes'), [])
        out.append({
            'name': safe(lambda g=g: g.get_name(), '?'),
            'nodes': len(nodes) if not isinstance(nodes, str) else nodes,
        })
    return out


def bp_report(path):
    info = {'asset_class': asset_class(path)}
    asset = unreal.load_asset(path)
    if asset is None:
        info['error'] = 'load failed'
        return info
    info['python_class'] = type(asset).__name__
    info['parent_class'] = safe(lambda: asset.get_editor_property('ParentClass').get_name(), None)
    info['generated_class'] = safe(lambda: asset.generated_class().get_name(), None)
    info['new_variables'] = safe(lambda: len(asset.get_editor_property('NewVariables')), None)
    info['function_graphs'] = graph_scale(safe(lambda: asset.get_editor_property('FunctionGraphs'), []))
    info['macros'] = graph_scale(safe(lambda: asset.get_editor_property('MacroGraphs'), []))
    info['ubergraphs'] = graph_scale(safe(lambda: asset.get_editor_property('UbergraphPages'), []))
    scs = safe(lambda: asset.get_editor_property('SimpleConstructionScript'))
    if scs and not isinstance(scs, str):
        info['components'] = [
            {
                'var': safe(lambda n=n: n.get_editor_property('VariableName').to_string(), None),
                'class': safe(lambda n=n: n.get_editor_property('ComponentClass').get_name(), None),
            }
            for n in (safe(lambda: scs.get_editor_property('AllNodes'), []) or [])
        ]
    return info


TARGETS = [
    '/Game/FluidNinjaLive/NinjaLive',
    '/Game/FluidNinjaLive/NinjaLiveComponent',
    '/Game/FluidNinjaLive/NinjaLiveTraceMesh',
    '/Game/FluidNinjaLive/NinjaLive_PresetManager',
    '/Game/FluidNinjaLive/NinjaLive_MemoryPoolManager',
    '/Game/FluidNinjaLive/NinjaLive_Utilities',
    '/Game/FluidNinjaLive/NinjaLive_InterfaceController',
]
for path in TARGETS:
    report[path] = bp_report(path)

# Reference graph asset the C++ port mirrors.
report['reference'] = {
    'core_sim_materials': safe(lambda: [str(m) for m in unreal.load_asset(
        '/Game/FluidNinjaLive/Cpp/Level01/BP_Level01_NinjaLive1_Cpp').get_editor_property('NinjaLiveComponent')], None),
}


def plain(value):
    if isinstance(value, dict):
        return {str(k): plain(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [plain(v) for v in value]
    if isinstance(value, (str, int, float, bool)) or value is None:
        return value
    return str(value)


(OUT / 'blueprints.json').write_text(json.dumps(plain(report), indent=1, ensure_ascii=False), encoding='utf-8')
for path, info in report.items():
    if path == 'reference':
        continue
    print('===', path.split('/')[-1], '| asset_class:', info.get('asset_class'), '| py:', info.get('python_class'))
    if 'error' in info:
        print('   ', info['error'])
        continue
    print('    parent:', info.get('parent_class'), '| generated:', info.get('generated_class'),
          '| vars:', info.get('new_variables'))
    print('    functions:', info.get('function_graphs'))
    print('    macros:', info.get('macros'))
    print('    ubergraph nodes:', info.get('ubergraphs'))
    print('    components:', info.get('components'))
print('reference:', report['reference'])
