import unreal,json
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
l.editor_play_simulate()
open('D:/JoJoEngine/ProjectAscend/Saved/TailPIEStart.json','w').write(json.dumps({'request':'simulate','pie':l.is_in_play_in_editor()}))
