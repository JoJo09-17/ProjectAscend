"""列出 Niagara 脚本（module/emitter/system）的全部节点与连线，用来定位要改的引脚。

    python Scripts/RunEditorPython.py Scripts/InspectNiagaraGraph.py
"""
import unreal

TARGETS = [
    '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic',
    '/Game/FluidNinjaLive/Core/Niagara/SPH/Grid2D_CreateUnitToWorldTransform',
    '/Game/FluidNinjaLive/Core/Niagara/SPH/Grid2D_SetResolution',
    '/Game/FluidNinjaLive/Core/Niagara/SPH/ViewRayToEmitterPlane_Static',
    '/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic',
]

for path in TARGETS:
    asset = unreal.load_asset(path)
    unreal.log('[Graph] ================= {} -> {}'.format(
        path, asset.get_class().get_name() if asset else 'None'))
    if not asset:
        continue
    lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(asset)
    for line in lines:
        unreal.log('[Graph]   {}'.format(line))
unreal.log('[Graph] DONE')
