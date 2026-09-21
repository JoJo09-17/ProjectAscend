"""定位哪个发射器在写 Particles.Position，并确认它是否有 InitializeParticle 的 Position Offset 输入。

    python Scripts/RunEditorPython.py Scripts/FindPositionWriter.py
"""
import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
current = '?'
for line in lines:
    stripped = line.strip()
    if stripped.startswith('[') and '] nodes=' in stripped:
        current = stripped.split(']')[0] + ']'
        unreal.log('[Pos] ---- {}'.format(current))
        continue
    if stripped.startswith('NiagaraNodeFunctionCall') or stripped.startswith('NiagaraNodeAssignment'):
        unreal.log('[Pos] {} {}'.format(current, stripped))
    # InitializeParticle 的位置相关输入
    if 'Position' in stripped and stripped.startswith('in '):
        unreal.log('[Pos] {}     {}'.format(current, stripped))
unreal.log('[Pos] DONE')
