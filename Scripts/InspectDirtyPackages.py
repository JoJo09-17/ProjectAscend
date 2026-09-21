"""List unsaved (dirty) packages and any recently touched Niagara/skeleton assets."""
import unreal

dirty_content = []
dirty_maps = []
try:
    dirty_content = [str(p.get_name()) for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
except Exception as error:  # noqa: BLE001
    dirty_content = [f'<{error}>']
try:
    dirty_maps = [str(p.get_name()) for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
except Exception as error:  # noqa: BLE001
    dirty_maps = [f'<{error}>']

print('dirty content packages:', len(dirty_content))
for name in dirty_content:
    print('   ', name)
print('dirty maps:', len(dirty_maps))
for name in dirty_maps:
    print('   ', name)

# Also report which Niagara systems currently loaded in memory mention a skeletal mesh DI.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
systems = registry.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Niagara', 'NiagaraSystem'), True)
print('niagara systems in project:', len(systems))
