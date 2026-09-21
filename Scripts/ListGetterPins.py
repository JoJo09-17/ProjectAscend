"""列出 fork 模块图里所有可作为克隆模板的 getter 输出引脚名。

    python Scripts/ListGetterPins.py
"""
import unreal

MODULE = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
module = unreal.load_asset(MODULE)
if not module:
    raise RuntimeError('module missing: ' + MODULE)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module)
current = '?'
for line in lines:
    stripped = line.strip()
    if stripped.startswith('NiagaraNode'):
        current = stripped
    # getter 节点的输出引脚：形如 "in None <- ..." 是输入；输出在 describe 里没直接列，
    # 所以改为找所有被引用的引脚名（它们就是 getter 的输出）
    if 'Local.Module.' in stripped or 'Module.Offset' in stripped:
        unreal.log('[Getters] {} | {}'.format(current[:60], stripped))
unreal.log('[Getters] DONE')
