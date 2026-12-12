import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
pa=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/PA_MuscularHornedGirl_Tail_Chaos')
out={'pa_methods':[x for x in dir(pa) if 'body' in x.lower() or 'constraint' in x.lower() or 'bone' in x.lower()], 'ue_classes':[x for x in dir(unreal) if 'AnimGraphNode_RigidBody' in x or 'AnimGraphNode_Root' in x or 'AnimGraphNode_Slot' in x], 'graph_methods':[x for x in dir(bp) if 'graph' in x.lower() or 'node' in x.lower()]}
try:
 c=unreal.AnimGraphNode_RigidBody
 nodes=bp.get_nodes_of_class(c)
 out['rigid_nodes']=[str(n) for n in nodes]
except Exception as e:out['node_error']=repr(e)
for b in ['DEF-tail','DEF-tail_001','DEF-tail_002','DEF-tail_003','DEF-tail_004','pelvis']:
 for method in ['get_body_index','find_body_index','get_body_setup']:
  try:out.setdefault('body_query',[]).append([b,method,str(getattr(pa,method)(unreal.Name(b)))])
  except Exception as e: pass
open('D:/JoJoEngine/ProjectAscend/Saved/TailFinalInspect.json','w').write(json.dumps(out,indent=2))
