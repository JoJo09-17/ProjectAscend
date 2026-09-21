"""Read-only dump of the grid->RT write module graph, to plan an additive write."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'

TARGETS = [
    '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteGridToRenderTargetBasic',
    '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic',
]


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return default if default is not None else f'<{type(exc).__name__}: {exc}>'


def node_label(node):
    """Best-effort label: called script for function-call nodes, else the class name."""
    for prop in ('FunctionScript', 'CalledGraph', 'FunctionScriptAssetObjectPath'):
        value = safe(lambda p=prop: node.get_editor_property(p))
        if value and not isinstance(value, str):
            return safe(lambda v=value: v.get_name(), None) or str(value)
        if isinstance(value, str) and value:
            return value
    return None


def dump(path):
    script = unreal.load_asset(path)
    if script is None:
        return {'error': 'load failed'}
    info = {
        'asset_class': type(script).__name__,
        'usage': safe(lambda: str(script.get_editor_property('Usage'))),
    }
    source = safe(lambda: script.get_editor_property('ScriptSource'))
    if not source or isinstance(source, str):
        info['source_error'] = source
        return info
    graph = safe(lambda: source.get_editor_property('NodeGraph'))
    if not graph or isinstance(graph, str):
        info['graph_error'] = graph
        return info
    nodes = safe(lambda: list(graph.get_editor_property('Nodes')), [])
    if isinstance(nodes, str):
        info['nodes_error'] = nodes
        return info
    out = []
    for node in nodes:
        entry = {
            'class': safe(lambda n=node: n.get_class().get_name()),
            'name': safe(lambda n=node: n.get_name()),
            'label': node_label(node),
            'comment': safe(lambda n=node: n.get_editor_property('NodeComment')),
        }
        pins = safe(lambda n=node: list(n.get_editor_property('Pins')), [])
        if not isinstance(pins, str):
            entry['pins'] = [
                {
                    'name': safe(lambda p=pin: str(p.get_editor_property('PinName'))),
                    'dir': safe(lambda p=pin: str(p.get_editor_property('Direction'))),
                    'default': safe(lambda p=pin: str(p.get_editor_property('DefaultValue'))[:60]),
                    'linked_to': [
                        safe(lambda l=link: (link.get_editor_property('LinkedTo').get_owner().get_name()
                                             if link.get_editor_property('LinkedTo') else None))
                        for link in safe(lambda p=pin: list(p.get_editor_property('LinkedTo')), [])
                        if not isinstance(safe(lambda p=pin: list(p.get_editor_property('LinkedTo')), []), str)
                    ],
                }
                for pin in pins
            ]
        out.append(entry)
    info['node_count'] = len(out)
    info['nodes'] = out
    return info


report = {}
for path in TARGETS:
    report[path] = dump(path)

for path, info in report.items():
    print('===', path)
    print('    class:', info.get('asset_class'), '| usage:', info.get('usage'),
          '| nodes:', info.get('node_count'))
    if 'error' in info or 'source_error' in info or 'graph_error' in info or 'nodes_error' in info:
        print('    PROBLEM:', {k: v for k, v in info.items() if 'error' in k})
        continue
    for node in info.get('nodes', []):
        label = node.get('label') or ''
        print(f"    [{node['class']}] {node['name']}  ->  {label}")
        for pin in node.get('pins', []):
            if pin.get('linked_to'):
                print(f"        {pin['dir'][:3]} {pin['name']} <- {pin['linked_to']}")

(OUT / 'write_module_graph.json').write_text(
    json.dumps(report, indent=1, ensure_ascii=False), encoding='utf-8')
print('\nwrote write_module_graph.json')
