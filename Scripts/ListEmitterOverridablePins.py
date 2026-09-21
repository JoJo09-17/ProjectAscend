"""列出系统内发射器的可覆盖输入引脚，找能驱动粒子位置的入口。

    python Scripts/RunEditorPython.py Scripts/ListEmitterOverridablePins.py
"""
import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
keep = False
for line in lines:
    stripped = line.strip()
    if stripped.startswith('NiagaraNode'):
        keep = ("'WriteParticlesToGridBasic'" in stripped or 'Position' in stripped
                or 'SetVariables' in stripped)
    if not keep:
        continue
    if any(token in line for token in ('Position', 'Offset', 'Spawn', 'Initialize')):
        unreal.log('[Pins] {}'.format(stripped))
unreal.log('[Pins] DONE')
