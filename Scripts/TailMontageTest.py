import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();a=next(x for x in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if x.get_class().get_name()=='BP_AscendFighter_C');m=a.get_component_by_class(unreal.SkeletalMeshComponent);anim=m.get_anim_instance()
mont=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_AM_Manny_Fighter_Light_01')
rate=anim.montage_play(mont,1.0)
open('D:/JoJoEngine/ProjectAscend/Saved/TailMontageTest.json','w').write(json.dumps({'montage':mont.get_name() if mont else None,'play_length':rate,'active':anim.get_current_active_montage().get_name() if anim.get_current_active_montage() else None},indent=2))
