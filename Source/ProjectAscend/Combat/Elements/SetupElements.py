"""Run inside Unreal: create the shared tuning DA, preserving any existing tuning."""
import unreal

path = '/Game/Combat/Elements/DA_Elements'
asset = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if asset is None:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendElementProfile)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'DA_Elements', '/Game/Combat/Elements', unreal.AscendElementProfile, factory)
assert isinstance(asset, unreal.AscendElementProfile), 'Element profile has the wrong class'
assert unreal.EditorAssetLibrary.save_loaded_asset(asset), 'Could not save elemental tuning'
print('ELEMENT_FOUNDATION_READY: ' + asset.get_path_name())
