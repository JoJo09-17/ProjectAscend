import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();a=next(x for x in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if x.get_class().get_name()=='BP_AscendFighter_C')
before=a.get_actor_location();a.set_actor_location(before+unreal.Vector(300,0,0),False,teleport=True)
open('D:/JoJoEngine/ProjectAscend/Saved/TailMoveTest.json','w').write(json.dumps({'before':[before.x,before.y,before.z],'after':[a.get_actor_location().x,a.get_actor_location().y,a.get_actor_location().z]}))
