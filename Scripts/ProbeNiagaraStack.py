"""探查 Python 的 Niagara 栈编辑 API（NiagaraPythonEmitter / Module / ScriptModuleInput）。

    python Scripts/ProbeNiagaraStack.py
"""
import unreal


def dump(name):
    cls = getattr(unreal, name, None)
    if cls is None:
        unreal.log('[S] {} MISSING'.format(name))
        return
    methods = []
    for attr in dir(cls):
        if attr.startswith('_'):
            continue
        try:
            value = getattr(cls, attr)
        except Exception:
            continue
        if callable(value) and not isinstance(value, type):
            methods.append(attr)
    unreal.log('[S] {}: {}'.format(name, sorted(methods)))


for cls_name in ('NiagaraPythonEmitter', 'NiagaraPythonModule', 'NiagaraPythonScriptModuleInput',
                 'NiagaraClipboardEditorScriptingUtilities', 'NiagaraClipboardFunctionInput',
                 'NiagaraStackEntry', 'NiagaraStackModuleItem', 'NiagaraStackItem',
                 'NiagaraEditorDataBase', 'VersionedNiagaraEmitterData'):
    dump(cls_name)

# 系统/发射器上能拿到什么
system = unreal.load_asset('/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace')
unreal.log('[S] system={}'.format(system))
if system:
    unreal.log('[S] system python methods: {}'.format(
        [a for a in dir(system) if 'emitter' in a.lower() or 'python' in a.lower()]))
    # 试几个可能的入口
    for entry in ('get_python_emitters', 'python_emitters', 'emitters'):
        try:
            value = getattr(system, entry)
            unreal.log('[S] system.{} = {}'.format(entry, value() if callable(value) else value))
        except Exception as error:
            unreal.log('[S] system.{} -> {}'.format(entry, type(error).__name__))
unreal.log('[S] DONE')
