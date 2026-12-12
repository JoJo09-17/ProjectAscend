import unreal
paths=['/Game/Characters/Players/Configuration/DA_Player_'+name for name in ['Saber','Archer','Fighter']]
unreal.EditorAssetLibrary.sync_browser_to_objects(paths)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([unreal.load_asset(p) for p in paths])
