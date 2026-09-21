import unreal
asset=unreal.load_asset('/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default')
assert asset
unreal.EditorAssetLibrary.sync_browser_to_objects([asset.get_path_name()])
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([asset])
