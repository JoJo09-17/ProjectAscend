import unreal,json
w=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/DevelopmentMap')
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
l.editor_request_begin_play()
open('D:/JoJoEngine/ProjectAscend/Saved/ComboDevPIEStart.json','w').write(json.dumps({'map':str(w),'pie_after':l.is_in_play_in_editor()}))
