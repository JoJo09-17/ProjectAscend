"""列出 fork 模块图里所有 parameter-map getter 变量名（克隆模板候选）。

    python Scripts/ListModuleGetters.py
"""
import unreal

MODULE = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
module = unreal.load_asset(MODULE)
if not module:
    raise RuntimeError('module missing: ' + MODULE)

for line in unreal.AscendEnergyEditorLibrary.list_parameter_getters(module):
    unreal.log('[G] {}'.format(line))
unreal.log('[G] DONE')
