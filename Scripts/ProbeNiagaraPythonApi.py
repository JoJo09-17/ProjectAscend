"""搜一遍 Python 里有没有 Niagara 图编辑相关的类/方法（C++ 路径已崩，看看 Python 侧有没有出口）。

    python Scripts/ProbeNiagaraPythonApi.py
"""
import unreal

KEYWORDS = ('niagara', 'graph', 'node', 'stack', 'emitter', 'parameter', 'script')

found = []
for name in dir(unreal):
    if name.startswith('_'):
        continue
    low = name.lower()
    if 'niagara' in low or 'stack' in low:
        found.append(name)
unreal.log('[PY] Niagara-ish classes: {}'.format(sorted(found)))

# 逐个看有没有图/栈编辑类的方法
for name in sorted(found):
    cls = getattr(unreal, name, None)
    if cls is None or not isinstance(cls, type):
        continue
    methods = []
    for attr in dir(cls):
        if attr.startswith('_'):
            continue
        try:
            value = getattr(cls, attr)
        except Exception:
            continue
        if callable(value) and not isinstance(value, type):
            low = attr.lower()
            if any(k in low for k in ('link', 'override', 'pin', 'input', 'getter', 'node', 'graph',
                                      'parameter')):
                methods.append(attr)
    if methods:
        unreal.log('[PY] {}: {}'.format(name, sorted(methods)[:30]))

# 编辑器库
for lib in ('NiagaraEditorLibrary', 'NiagaraEditorUtilities', 'NiagaraStackGraphUtilities',
            'NiagaraEditorSubsystem'):
    unreal.log('[PY] {} present = {}'.format(lib, hasattr(unreal, lib)))
unreal.log('[PY] DONE')
