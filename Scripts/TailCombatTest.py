import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0)
a=next(x for x in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if x.get_class().get_name()=='BP_AscendFighter_C');pc.possess(a)
c=a.get_component_by_class(unreal.AscendMeleeCombatComponent);m=a.get_component_by_class(unreal.SkeletalMeshComponent);anim=m.get_anim_instance()
accepted=c.request_attack(False);active=anim.get_current_active_montage()
open('D:/JoJoEngine/ProjectAscend/Saved/TailCombatTest.json','w').write(json.dumps({'accepted':accepted,'active':active.get_name() if active else None,'profile':str(c.get_editor_property('profile')),'pc_pawn':str(pc.get_controlled_pawn())},indent=2))
