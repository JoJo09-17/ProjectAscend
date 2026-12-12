import unreal,json
mesh=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter')
sk=mesh.get_editor_property('skeleton')
arr=sk.get_editor_property('bone_tree')
out={'len':len(arr),'items':[]}
for i,n in enumerate(arr):
 d={'i':i,'str':str(n),'dir':[x for x in dir(n) if not x.startswith('_')]}
 for p in ['name','parent_index','bone_name','translation_retargeting_mode']:
  try:d[p]=str(n.get_editor_property(p))
  except:pass
 if i < 5 or i > 170: out['items'].append(d)
open('D:/JoJoEngine/ProjectAscend/Saved/TailBoneAPI.json','w').write(json.dumps(out,indent=2))

