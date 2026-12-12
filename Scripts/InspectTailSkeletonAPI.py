import unreal,json
mesh=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter')
sk=mesh.get_editor_property('skeleton')
out={'skeleton':str(sk),'dir':[x for x in dir(sk) if 'bone' in x.lower() or 'reference' in x.lower() or 'pose' in x.lower()], 'props':[]}
for p in ['bone_tree','bone_tree_bones','preview_mesh','reference_skeleton']:
 try: out['props'].append([p,str(sk.get_editor_property(p))])
 except Exception as e: out['props'].append([p,str(e)])
open('D:/JoJoEngine/ProjectAscend/Saved/TailSkeletonAPI.json','w').write(json.dumps(out,indent=2))
