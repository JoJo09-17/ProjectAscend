"""列出可用的 spawn API（在 PIE 内查）。"""
import unreal

for owner in (unreal.GameplayStatics, unreal.EditorLevelUtils):
    names = [n for n in dir(owner) if 'spawn' in n.lower() or 'deferred' in n.lower()]
    unreal.log('[SpawnApi] {}: {}'.format(owner.__name__ if hasattr(owner, '__name__') else owner, names))

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
unreal.log('[SpawnApi] game world = {}'.format(world))
if world:
    unreal.log('[SpawnApi] world methods with spawn: {}'.format(
        [n for n in dir(world) if 'spawn' in n.lower()]))
unreal.log('[SpawnApi] DONE')
