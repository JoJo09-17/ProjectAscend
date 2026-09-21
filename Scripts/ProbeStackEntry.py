"""找到 Python Niagara 栈 API 的入口，并检查模块输入当前是本地值还是链接值。

    python Scripts/ProbeStackEntry.py
"""
import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
system = unreal.load_asset(SYSTEM)

# 入口候选：NiagaraEmitter / NiagaraScript 上的 python 相关方法
for cls_name in ('NiagaraEmitter', 'NiagaraScript', 'NiagaraPythonEmitter'):
    cls = getattr(unreal, cls_name, None)
    if cls is None:
        continue
    methods = [a for a in dir(cls) if 'python' in a.lower() or 'module' in a.lower()]
    unreal.log('[E] {} -> {}'.format(cls_name, methods))

# 拿发射器资产试试
for path in ('/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic',
             '/Game/FluidNinjaLive/PanelSpace/NE_ParticleCaptureBasic_PanelSpace'):
    asset = unreal.load_asset(path)
    if not asset:
        unreal.log('[E] {} missing'.format(path))
        continue
    unreal.log('[E] {} class={}'.format(path, asset.get_class().get_name()))
    for entry in ('get_python_emitter', 'python_emitter'):
        try:
            value = getattr(asset, entry)
            py_emitter = value() if callable(value) else value
            unreal.log('[E]   {}.{} = {}'.format(path, entry, py_emitter))
            if py_emitter:
                unreal.log('[E]   modules: {}'.format([m.get_name() for m in py_emitter.get_modules()]))
            break
        except Exception as error:
            unreal.log('[E]   {}.{} -> {}: {}'.format(path, entry, type(error).__name__, error))
unreal.log('[E] DONE')
