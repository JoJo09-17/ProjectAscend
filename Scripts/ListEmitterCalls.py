"""列出系统内所有发射器的所有函数调用节点，找写 Particles.Position 的那个。

    python Scripts/RunEditorPython.py Scripts/ListEmitterCalls.py
"""
import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
for line in lines:
    stripped = line.strip()
    if 'User.' in stripped and ('in ' in stripped or 'Get' in stripped):
        unreal.log('[Calls] USER {}'.format(stripped))
unreal.log('[Calls] --- function calls ---')
for line in lines:
    stripped = line.strip()
    if stripped.startswith('NiagaraNodeFunctionCall') or stripped.startswith('['):
        unreal.log('[Calls] {}'.format(stripped))
unreal.log('[Calls] DONE')
