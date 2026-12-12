import unreal,json
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
out={'methods':[x for x in dir(l) if 'play' in x.lower() or 'pie' in x.lower()], 'world':str(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world())}
open('D:/JoJoEngine/ProjectAscend/Saved/LevelEditorAPIs.json','w').write(json.dumps(out,indent=2))
