import unreal,json
l=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
out={'methods':[m for m in dir(l) if 'play' in m.lower() or 'simulate' in m.lower()],'editor_world':str(world),'actors':[a.get_class().get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Actor)][:30]}
open('D:/JoJoEngine/ProjectAscend/Saved/ComboEditorCheck.json','w').write(json.dumps(out,indent=2))
