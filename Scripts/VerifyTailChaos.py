import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
pa=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/PA_MuscularHornedGirl_Tail_Chaos')
rb=bp.get_nodes_of_class(unreal.AnimGraphNode_RigidBody)
results=[]
for n in rb:
 node=n.get_editor_property('node'); asset=node.get_editor_property('override_physics_asset')
 results.append({'graph':n.get_outer().get_name(),'name':n.get_name(),'physics_asset':asset.get_path_name() if asset else None,'use_mesh_default':node.get_editor_property('bDefaultToSkeletalMeshPhysicsAsset'),'default_simulated':node.get_editor_property('bUseDefaultAsSimulated')})
out={'rigid_nodes':results,'constraint_count':len(pa.get_constraints(True)),'dirty':len(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())+len(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())}
open('D:/JoJoEngine/ProjectAscend/Saved/TailFinalVerification.json','w').write(json.dumps(out,indent=2))
