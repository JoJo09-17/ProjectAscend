"""Read-only: open the composite material and trace what VeloOffsetX/Y actually drive."""
import unreal

MAT_PATH = '/Game/FluidNinjaLive/Core/FluidSim/M_CompositeAndGradient'
mat = unreal.load_asset(MAT_PATH)
if mat is None:
    raise RuntimeError('material load failed')

# Material graphs are lazily loaded; opening the asset populates the expressions array.
try:
    unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([mat])
    print('opened material editor tab')
except Exception as exc:  # noqa: BLE001
    print(f'open_editor_for_assets unavailable: {exc}')


def read_expressions():
    try:
        return list(mat.get_editor_property('expressions'))
    except Exception as exc:  # noqa: BLE001
        print(f'expressions read failed: {exc}')
        return []


expressions = read_expressions()
print(f'expression count: {len(expressions)}')


def input_links(expr):
    """Collect (pin name, producer expression name) for every expression-input pin."""
    links = []
    for prop in dir(expr):
        if prop.startswith('_'):
            continue
        try:
            value = expr.get_editor_property(prop)
        except Exception:  # noqa: BLE001
            continue
        producer = None
        if hasattr(value, 'get_editor_property'):
            try:
                inner = value.get_editor_property('expression')
            except Exception:  # noqa: BLE001
                inner = None
            if inner is not None and hasattr(inner, 'get_name'):
                producer = f'{inner.get_class().get_name()}:{inner.get_name()}'
        elif isinstance(value, list):
            for item in value:
                try:
                    inner = item.get_editor_property('expression')
                except Exception:  # noqa: BLE001
                    continue
                if inner is not None and hasattr(inner, 'get_name'):
                    producer = f'{inner.get_class().get_name()}:{inner.get_name()}'
        if producer:
            links.append((prop, producer))
    return links


param_names = {}
for expr in expressions:
    cls = expr.get_class().get_name()
    if 'Parameter' in cls or 'Constant' in cls:
        try:
            name = str(expr.get_editor_property('parameter_name'))
        except Exception:  # noqa: BLE001
            name = '<no name>'
        param_names[f'{cls}:{expr.get_name()}'] = name

print('\n--- parameters in this material ---')
for key, name in sorted(param_names.items(), key=lambda kv: kv[1]):
    print(f'  {name}   [{key}]')

WATCH = {'VeloOffsetX', 'VeloOffsetY', 'VeloStrength', 'VeloInputTile', 'VeloRotate', 'DensityTxtScale'}
print('\n--- consumers of watched parameters ---')
for expr in expressions:
    key = f'{expr.get_class().get_name()}:{expr.get_name()}'
    label = param_names.get(key)
    if label not in WATCH:
        continue
    consumers = [f'{e.get_class().get_name()}:{e.get_name()} <- pin {pin}'
                 for e in expressions for pin, producer in input_links(e) if producer == key]
    print(f'  {label} ({key})')
    for consumer in consumers:
        print(f'      -> {consumer}')
    if not consumers:
        print('      -> <no in-graph consumer found>')

print('\n--- texture inputs of the graph ---')
for expr in expressions:
    cls = expr.get_class().get_name()
    if 'Texture' in cls:
        try:
            pname = str(expr.get_editor_property('parameter_name'))
        except Exception:  # noqa: BLE001
            pname = '<no param name>'
        print(f'  {cls}:{expr.get_name()}  param={pname}')
