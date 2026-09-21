"""只 dump WriteParticlesToGridBasic 模块图，聚焦 ViewRayToEmitterPlane 那个节点的连线。

    python Scripts/RunEditorPython.py Scripts/InspectWriteModule.py
"""
import unreal

MODULE = '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic'

module = unreal.load_asset(MODULE)
lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module)
for line in lines:
    unreal.log('[WM] {}'.format(line))

# 只把关键节点的输入打出来，避免日志被淹
keep = False
for line in lines:
    if line.strip().startswith('NiagaraNode'):
        keep = ('FunctionCall' in line or 'ParameterMapGet' in line or 'ParameterMapSet' in line
                or 'StaticSwitch' in line or 'CustomHlsl' in line or 'Reroute' in line)
    if keep and ('in ' in line or line.strip().startswith('NiagaraNode')):
        unreal.log('[WM-KEY] {}'.format(line))
unreal.log('[WM] DONE')
