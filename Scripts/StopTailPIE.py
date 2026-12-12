import unreal,json
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);before=l.is_in_play_in_editor()
if before:l.editor_request_end_play()
open('D:/JoJoEngine/ProjectAscend/Saved/TailPIEStop.json','w').write(json.dumps({'was_pie':before}))
