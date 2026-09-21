"""Read-only: which RT does NS_Bonfire write into, and which parameters does the host have to supply?

    python Scripts/RunEditorPython.py Scripts/InspectBonfireWiring.py
"""
import unreal

SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
CANDIDATE_RTS = [
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RT_Bonfire',
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RT_NiagaraCapture',
    '/Game/Combat/Energy/RT_Bonfire',
]

system = unreal.load_asset(SYSTEM)
unreal.log('[Bonfire] system={}'.format(system.get_path_name() if system else 'None'))
if system:
    names = [str(n) for n in unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(system)]
    unreal.log('[Bonfire] exposed user parameters ({}): {}'.format(len(names), sorted(names)))
    unreal.log('[Bonfire] emitters={}'.format(
        unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)))

for path in CANDIDATE_RTS:
    rt = unreal.load_asset(path)
    if rt:
        unreal.log('[Bonfire] RT exists: {} {}x{} fmt={}'.format(
            path, rt.get_editor_property('size_x'), rt.get_editor_property('size_y'),
            rt.get_editor_property('render_target_format')))
    else:
        unreal.log('[Bonfire] RT missing: {}'.format(path))

# Anything in the project that already points at this system tells us who owns the container.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
referencers = []
for asset in registry.get_assets_by_path('/Game', True):
    pass
unreal.log('[Bonfire] (referencer scan skipped: too slow from Python)')
unreal.log('[Bonfire] DONE')
