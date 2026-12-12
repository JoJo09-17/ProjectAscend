import unreal
folder='/Game/Combat/FX/Saber/Light/'
paths=[folder+'DA_SaberFX_Light_Set',folder+'DA_SaberFX_Fire',folder+'DA_SaberFX_Water']
unreal.EditorAssetLibrary.sync_browser_to_objects(paths)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([unreal.load_asset(p) for p in paths])
