import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
out=[]
for cls in [unreal.AnimGraphNode_Root,unreal.AnimGraphNode_Slot,unreal.AnimGraphNode_RigidBody]:
 try: nodes=bp.get_nodes_of_class(cls)
 except Exception as e: nodes=[]
 for n in nodes:
  row={'name':n.get_name(),'class':n.get_class().get_name(),'pins':[]}
  try:
   for p in n.get_editor_property('pins'):
    pn=p.get_editor_property('pin_name'); direction=p.get_editor_property('direction');pt=p.get_editor_property('pin_type')
    row['pins'].append({'name':str(pn),'dir':str(direction),'cat':str(pt.get_editor_property('pin_category')),'sub':str(pt.get_editor_property('pin_sub_category')),'linked':len(p.get_editor_property('linked_to')),'to':[x.get_outer().get_name()+'.'+str(x.get_editor_property('pin_name')) for x in p.get_editor_property('linked_to')]})
  except Exception as e:row['pin_error']=repr(e)
  if n.get_class()==unreal.AnimGraphNode_RigidBody:
   nd=n.get_editor_property('node'); row['physics_asset']=str(nd.get_editor_property('override_physics_asset'))
  out.append(row)
open('D:/JoJoEngine/ProjectAscend/Saved/TailGraphDetail.json','w').write(json.dumps(out,indent=2))
