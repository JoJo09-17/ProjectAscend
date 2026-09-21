"""Read-only survey of the FluidNinja system: original Blueprints, C++ port surface, sim materials.

Writes a JSON report to Saved/FluidNinjaSystem/survey.json. Does not modify or save assets.
"""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'
OUT.mkdir(parents=True, exist_ok=True)
report = {}


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return default if default is not None else f'<{type(exc).__name__}: {exc}>'


def pin_type(pin):
    if pin is None:
        return None
    sub = safe(lambda: pin.get_editor_property('PinSubCategoryObject'))
    return {
        'category': safe(lambda: str(pin.get_editor_property('PinCategory'))),
        'sub': safe(lambda: sub.get_name() if sub else None, None),
        'container': safe(lambda: str(pin.get_editor_property('ContainerType'))),
    }


def blueprint_info(path):
    bp = unreal.load_asset(path)
    if bp is None:
        return {'error': 'load failed'}
    info = {}
    gen = safe(lambda: bp.generated_class())
    info['generated_class'] = safe(lambda: gen.get_name(), None)
    info['parent_class'] = safe(lambda: gen.get_super_class().get_name(), None)
    info['parent_class_path'] = safe(lambda: gen.get_super_class().get_path_name(), None)

    variables = safe(lambda: bp.get_editor_property('NewVariables'), [])
    varlist = []
    if not isinstance(variables, str):
        for var in variables:
            varlist.append({
                'name': safe(lambda v=var: var.get_editor_property('VarName'), None),
                'type': pin_type(safe(lambda v=var: v.get_editor_property('VarType'))),
                'category': safe(lambda v=var: str(v.get_editor_property('Category')), None),
                'default': safe(lambda v=var: str(v.get_editor_property('DefaultValue'))[:200], None),
            })
    info['variables'] = varlist

    info['functions'] = safe(
        lambda: [g.get_name() for g in bp.get_editor_property('FunctionGraphs')], [])
    info['event_graphs'] = safe(
        lambda: [g.get_name() for g in bp.get_editor_property('UbergraphPages')], [])
    info['macros'] = safe(
        lambda: [g.get_name() for g in bp.get_editor_property('MacroGraphs')], [])

    scs = safe(lambda: bp.get_editor_property('SimpleConstructionScript'))
    comps = []
    if scs and not isinstance(scs, str):
        for node in safe(lambda: scs.get_editor_property('AllNodes'), []) or []:
            comps.append({
                'name': safe(lambda n=node: n.get_editor_property('VariableName').to_string(), None),
                'class': safe(lambda n=node: n.get_editor_property('ComponentClass').get_name(), None),
            })
    info['components'] = comps
    info['interfaces'] = safe(
        lambda: [i.get_name() for i in gen.get_interfaces()], [])
    return info


BLUEPRINTS = [
    '/Game/FluidNinjaLive/NinjaLiveComponent',
    '/Game/FluidNinjaLive/NinjaLive',
    '/Game/FluidNinjaLive/NinjaLive_PresetManager',
    '/Game/FluidNinjaLive/NinjaLive_MemoryPoolManager',
    '/Game/FluidNinjaLive/NinjaLive_Utilities',
    '/Game/FluidNinjaLive/NinjaLive_InterfaceController',
    '/Game/FluidNinjaLive/NinjaLiveTraceMesh',
    '/Game/FluidNinjaLive/Cpp/Level01/BP_Level01_NinjaLive1_Cpp',
]
report['blueprints'] = {p: blueprint_info(p) for p in BLUEPRINTS}


def class_surface(class_path):
    cls = unreal.load_class(None, class_path)
    if cls is None:
        return {'error': f'class not found: {class_path}'}
    cdo = unreal.get_default_object(cls)
    props = []
    for name in sorted(dir(cdo)):
        if name.startswith('_'):
            continue
        try:
            value = getattr(cdo, name)
        except Exception:  # noqa: BLE001
            continue
        if callable(value):
            continue
        text = str(value)
        if len(text) > 120:
            text = text[:120] + '...'
        props.append({'name': name, 'value': text})
    return {
        'super': safe(lambda: cls.get_super_class().get_name(), None),
        'property_count': len(props),
        'properties': props,
        'methods': sorted(n for n in dir(cdo) if not n.startswith('_') and callable(getattr(cdo, n, None))),
    }


CPP_CLASSES = [
    '/Script/FluidNinjaCpp.FluidNinjaCppComponent',
    '/Script/FluidNinjaCpp.FluidNinjaCppActor',
    '/Script/FluidNinjaCpp.FluidNinjaCppVolumeSmokeComponent',
    '/Script/FluidNinjaCpp.FluidNinjaPresetAsset',
    '/Script/FluidNinjaCpp.FluidNinjaWaterPreset',
]
report['cpp_classes'] = {c: class_surface(c) for c in CPP_CLASSES}


def material_info(path):
    mat = unreal.load_asset(path)
    if mat is None:
        return {'error': 'load failed'}
    mel = unreal.MaterialEditingLibrary
    exprs = safe(lambda: mat.get_editor_property('expressions'), [])
    classes = {}
    funcs = set()
    if not isinstance(exprs, str):
        for expr in exprs:
            cname = safe(lambda e=expr: e.get_class().get_name(), '?')
            classes[cname] = classes.get(cname, 0) + 1
            fn = safe(lambda e=expr: e.get_editor_property('MaterialFunction'))
            if fn and not isinstance(fn, str):
                funcs.add(safe(lambda f=fn: f.get_path_name(), '?'))
    return {
        'expression_count': len(exprs) if not isinstance(exprs, str) else None,
        'expression_classes': classes,
        'material_functions': sorted(funcs),
        'scalar_params': safe(lambda: mel.get_scalar_parameter_names(mat), []),
        'vector_params': safe(lambda: mel.get_vector_parameter_names(mat), []),
        'texture_params': safe(lambda: mel.get_texture_parameter_names(mat), []),
        'static_switch_params': safe(lambda: mel.get_static_switch_parameter_names(mat), []),
    }


for folder in ['/Game/FluidNinjaLive/Core/FluidSim',
               '/Game/FluidNinjaLive/Core/FluidSim/MI_Float',
               '/Game/FluidNinjaLive/Core/FluidSim/Functions',
               '/Game/FluidNinjaLive/Core/Materials']:
    assets = safe(lambda f=folder: unreal.EditorAssetLibrary.list_assets(f, recursive=False, include_folder=False), [])
    if isinstance(assets, str):
        report.setdefault('folders', {})[folder] = assets
        continue
    report.setdefault('folders', {})[folder] = sorted(a.split('.')[-1] for a in assets)

for mat in ['/Game/FluidNinjaLive/Core/FluidSim/M_FluidSim',
            '/Game/FluidNinjaLive/Core/FluidSim/M_FluidSim_Advection',
            '/Game/FluidNinjaLive/Core/Materials/M_Output',
            '/Game/FluidNinjaLive/OutputMaterials/BaseMaterials/M_OutputBase']:
    report.setdefault('materials', {})[mat] = material_info(mat)

levels = safe(lambda: unreal.EditorAssetLibrary.list_assets('/Game/FluidNinjaLive/Cpp', recursive=True, include_folder=False), [])
report['cpp_assets'] = sorted(levels.split('.')[-1] for levels in levels) if not isinstance(levels, str) else levels

(OUT / 'survey.json').write_text(json.dumps(report, indent=1, ensure_ascii=False), encoding='utf-8')
print(f'wrote {OUT / "survey.json"}')
print(json.dumps({k: (list(v)[:40] if isinstance(v, dict) else v) for k, v in report.items()}, ensure_ascii=False)[:2000])
