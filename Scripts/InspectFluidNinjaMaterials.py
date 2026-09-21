"""Read-only introspection of the FluidNinja simulation materials and output materials."""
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


def names(fn):
    """Run a MaterialEditingLibrary query and coerce FName results to plain strings."""
    value = safe(fn, [])
    if isinstance(value, str) or not isinstance(value, (list, tuple)):
        return value
    return [str(item) for item in value]


def expr_name(expr):
    return safe(lambda: expr.get_class().get_name(), '?')


def material_report(path):
    mat = unreal.load_asset(path)
    if mat is None:
        return {'error': 'load failed', 'path': path}
    mel = unreal.MaterialEditingLibrary
    exprs = safe(lambda: list(mat.get_editor_property('expressions')), [])
    classes = {}
    funcs = []
    for expr in exprs:
        name = expr_name(expr)
        classes[name] = classes.get(name, 0) + 1
        fn = safe(lambda e=expr: e.get_editor_property('MaterialFunction'))
        if fn and not isinstance(fn, str):
            fpath = safe(lambda f=fn: f.get_path_name(), None)
            if fpath and fpath not in funcs:
                funcs.append(fpath)
    info = {
        'class': safe(lambda: mat.get_class().get_name(), None),
        'parent': safe(lambda: mat.get_editor_property('parent').get_path_name(), None),
        'expression_count': len(exprs),
        'expression_classes': dict(sorted(classes.items(), key=lambda kv: -kv[1])),
        'material_functions': sorted(funcs),
        'scalar_params': names(lambda: mel.get_scalar_parameter_names(mat)),
        'vector_params': names(lambda: mel.get_vector_parameter_names(mat)),
        'texture_params': names(lambda: mel.get_texture_parameter_names(mat)),
        'static_switch_params': names(lambda: mel.get_static_switch_parameter_names(mat)),
    }
    return info


SIM = [
    '/Game/FluidNinjaLive/Core/FluidSim/M_Advection',
    '/Game/FluidNinjaLive/Core/FluidSim/M_CollisionPainter',
    '/Game/FluidNinjaLive/Core/FluidSim/M_CollisionPainterOffset',
    '/Game/FluidNinjaLive/Core/FluidSim/M_CompositeAndGradient',
    '/Game/FluidNinjaLive/Core/FluidSim/M_Divergence',
    '/Game/FluidNinjaLive/Core/FluidSim/M_Pressure',
]
report['sim_materials'] = {p: material_report(p) for p in SIM}

def plain(value):
    """Recursively coerce unreal containers/objects into JSON-serializable plain data."""
    if isinstance(value, dict):
        return {str(k): plain(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [plain(v) for v in value]
    if isinstance(value, (str, int, float, bool)) or value is None:
        return value
    if hasattr(value, '__iter__'):
        try:
            return [plain(v) for v in value]
        except TypeError:
            pass
    return str(value)


def asset_names(folder, recursive=False):
    assets = safe(lambda: unreal.EditorAssetLibrary.list_assets(folder, recursive=recursive, include_folder=False), [])
    if isinstance(assets, str):
        return assets
    return sorted(a.split('.')[-1] for a in assets)


mi_assets = asset_names('/Game/FluidNinjaLive/Core/FluidSim/MI_Float')
if isinstance(mi_assets, list):
    report['sim_material_instances'] = {
        f'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/{n}': material_report(
            f'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/{n}') for n in mi_assets}

report['output_base_materials'] = asset_names('/Game/FluidNinjaLive/OutputMaterials/BaseMaterials')
report['output_materials_root'] = asset_names('/Game/FluidNinjaLive/OutputMaterials')

for folder in ['/Game/FluidNinjaLive/Core/Niagara/Systems', '/Game/FluidNinjaLive/Core/GUI',
               '/Game/FluidNinjaLive/Presets']:
    report.setdefault('folders', {})[folder] = asset_names(folder)

for p in ['/Game/FluidNinjaLive/OutputMaterials/BaseMaterials/M_NinjaLive_OutputBase',
          '/Game/FluidNinjaLive/InputMaterials/M_NinjaLive_InputBase']:
    report.setdefault('extra_materials', {})[p] = material_report(p)

(OUT / 'materials.json').write_text(
    json.dumps(plain(report), indent=1, ensure_ascii=False), encoding='utf-8')
print('wrote materials.json')
for name, info in report['sim_materials'].items():
    print('===', name.split('/')[-1])
    if 'error' in info:
        print('  ', info['error'])
        continue
    print('   exprs:', info['expression_classes'])
    print('   funcs:', info['material_functions'])
    print('   scalars:', info['scalar_params'])
    print('   textures:', info['texture_params'])
    print('   switches:', info['static_switch_params'])
print('output base materials:', report['output_base_materials'])
print('niagara systems:', report['folders'].get('/Game/FluidNinjaLive/Core/Niagara/Systems'))
print('presets (first 20):', (report['folders'].get('/Game/FluidNinjaLive/Presets') or [])[:20])
