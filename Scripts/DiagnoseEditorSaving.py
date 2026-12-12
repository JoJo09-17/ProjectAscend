import unreal
print('COMMAND_LINE',unreal.SystemLibrary.get_command_line())
print('PIE',unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
print('DIRTY_CONTENT',[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
print('DIRTY_MAPS',[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
