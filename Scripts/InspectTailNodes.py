import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny');out=[]
for cls in [unreal.AnimGraphNode_Root,unreal.AnimGraphNode_Slot,unreal.AnimGraphNode_RigidBody]:
 for n in bp.get_nodes_of_class(cls):
  d={'name':n.get_name(),'outer':n.get_outer().get_name(),'class':n.get_class().get_name()}
  for prop in ['node_pos_x','node_pos_y']:
   try:d[prop]=n.get_editor_property(prop)
   except:pass
  if cls==unreal.AnimGraphNode_Slot:
   try:d['slot_name']=str(n.get_editor_property('node').get_editor_property('slot_name'))
   except Exception as e:d['slot_error']=repr(e)
  if cls==unreal.AnimGraphNode_RigidBody:
   try:
    st=n.get_editor_property('node');d['physics_asset']=str(st.get_editor_property('override_physics_asset'));d['sim_default']=st.get_editor_property('b_default_to_skeletal_mesh_physics_asset')
   except Exception as e:d['node_error']=repr(e)
  out.append(d)
open('D:/JoJoEngine/ProjectAscend/Saved/TailNodes.json','w').write(json.dumps(out,indent=2))
