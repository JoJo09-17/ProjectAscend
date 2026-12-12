import unreal,json
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
open('D:/JoJoEngine/ProjectAscend/Saved/TailPIEStatus.json','w').write(json.dumps({'pie':l.is_in_play_in_editor(),'world':str(w)}))
