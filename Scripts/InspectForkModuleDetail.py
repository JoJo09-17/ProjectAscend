"""细看 fork 模块里给 LOCAL.ParticleWorldPosition 赋值的那个节点及其上游。

    python Scripts/InspectForkModuleDetail.py
"""
import unreal

MODULE = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
module = unreal.load_asset(MODULE)
if not module:
    raise RuntimeError('module missing: ' + MODULE)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module)
for line in lines:
    stripped = line.strip()
    # 参数集、If、以及任何提到 ParticleWorldPosition 的行
    if ('ParticleWorldPosition' in stripped or 'ParameterMapSet' in stripped
            or stripped.startswith('NiagaraNodeIf') or stripped.startswith('NiagaraNodeParameterMapGet')
            or stripped.startswith('NiagaraNodeInput') or 'PositionToVector' in stripped
            or 'TruncatePositionToVector' in stripped or 'Emitter.LocalSpace' in stripped):
        unreal.log('[Fork] {}'.format(stripped))
unreal.log('[Fork] DONE')
