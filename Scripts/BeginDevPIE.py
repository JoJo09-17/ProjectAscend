import unreal,json
le=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
le.editor_request_begin_play()
open('D:/JoJoEngine/ProjectAscend/Saved/ComboDevPIEStart.json','w').write(json.dumps({'pie':le.is_in_play_in_editor()}))
