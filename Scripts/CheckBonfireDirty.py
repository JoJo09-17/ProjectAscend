"""Report dirty state and disk-vs-memory status for the NS_Bonfire family."""
import unreal

TARGETS = [
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire',
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1',
    '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace',
    '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace',
    '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic',
    '/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic',
]

dirty_names = set()
for pkg in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages():
    dirty_names.add(pkg.get_name())
    unreal.log('[dirty-map] {}'.format(pkg.get_name()))
for pkg in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages():
    dirty_names.add(pkg.get_name())
    unreal.log('[dirty-content] {}'.format(pkg.get_name()))

for path in TARGETS:
    name = path.rsplit('/', 1)[-1]
    exists = unreal.EditorAssetLibrary.does_asset_exist(path)
    unreal.log('[asset] {} exists={} dirty={}'.format(
        path, exists, name in dirty_names))

unreal.log('[done] CheckBonfireDirty')
