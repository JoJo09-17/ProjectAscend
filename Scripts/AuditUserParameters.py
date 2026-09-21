"""把系统内每个 User. 参数在图中被谁读取全部列出来，找还没试过的驱动入口。

    python Scripts/AuditUserParameters.py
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
    if 'User.' in stripped:
        unreal.log('[U] {} {}'.format(current, stripped))
unreal.log('[U] --- 模块输入引脚 ---')
current = '?'
for line in lines:
    stripped = line.strip()
    if stripped.startswith('[') and '] nodes=' in stripped:
        current = stripped.split(']')[0] + ']'
    if 'SphereLocation' in stripped or 'InitializeParticle.' in stripped:
        unreal.log('[U] {} {}'.format(current, stripped))
unreal.log('[U] DONE')
