import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();a=next(x for x in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if x.get_class().get_name()=='BP_AscendFighter_C')
before=a.get_actor_rotation();a.set_actor_rotation(unreal.Rotator(0,135,0),False)
open('D:/JoJoEngine/ProjectAscend/Saved/TailRotateTest.json','w').write(json.dumps({'before':[before.pitch,before.yaw,before.roll],'after':[a.get_actor_rotation().pitch,a.get_actor_rotation().yaw,a.get_actor_rotation().roll]},indent=2))
