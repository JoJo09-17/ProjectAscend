"""Reload the current editor map to drop unsaved preview state."""
import unreal

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world, 'no editor world'
path = world.get_path_name().split(':')[0]
print('reloading', path)
assert unreal.EditorLoadingAndSavingUtils.load_map(path), 'reload failed'
print('RELOADED', path)
