import unreal,json
mesh=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter'); sk=mesh.get_editor_property('skeleton'); arr=sk.get_editor_property('bone_tree')
out=[]
for i,n in enumerate(arr):
 try: name=str(n.get_editor_property('name_deprecated'))
 except Exception as e: name=str(e)
 try: par=n.get_editor_property('parent_index_deprecated')
 except Exception as e: par=str(e)
 if 'tail' in name.lower() or 'pelvis' in name.lower(): out.append([i,name,par])
open('D:/JoJoEngine/ProjectAscend/Saved/TailBoneNames.json','w').write(json.dumps(out,indent=2))
