import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
actor=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if a.get_class().get_name()=='BP_AscendFighter_C')
mesh=actor.get_component_by_class(unreal.SkeletalMeshComponent); anim=mesh.get_anim_instance()
out={'actor':actor.get_name(),'mesh':str(mesh.get_editor_property('skeletal_mesh_asset')),'anim':str(anim.get_class().get_path_name()),'space':str(unreal.RelativeTransformSpace.RTS_COMPONENT),'bones':{}}
for name in ['root','pelvis','DEF-tail','DEF-tail_001','DEF-tail_002','DEF-tail_003','DEF-tail_004']:
 t=mesh.get_socket_transform(unreal.Name(name),unreal.RelativeTransformSpace.RTS_COMPONENT)
 out['bones'][name]=[t.translation.x,t.translation.y,t.translation.z]
open('D:/JoJoEngine/ProjectAscend/Saved/TailPIESample.json','w').write(json.dumps(out,indent=2))
