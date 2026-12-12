"""Attach Azure's four body-tail segments to the animated pelvis using a dedicated Chaos asset."""
import unreal

folder='/Game/ArtAsset/Character/AzureDemonGirl/Gameplay'
mesh=unreal.load_asset(folder+'/Mesh/SK_AzureDemonGirl_Archer')
bp=unreal.load_asset(folder+'/Animations/AzureDemonGirl_ABP_Archer_Manny')
source=mesh.get_editor_property('physics_asset')
path=folder+'/Mesh/PA_AzureDemonGirl_Archer_Tail_Chaos'
def tail_nodes():
    return [n for n in bp.get_nodes_of_class(unreal.AnimGraphNode_RigidBody)
            if (pa:=n.get_editor_property('node').get_editor_property('override_physics_asset')) and pa.get_path_name().split('.')[0]==path]
if not tail_nodes():
    assert unreal.AscendMeleeEditorLibrary.configure_chaos_tail_simulation(bp,mesh,source,'DEF-tail',4)
pa=unreal.load_asset(path)
graph_node,=tail_nodes()
node=graph_node.get_editor_property('node')
# Simulate relative to the animated pelvis. Feed bounded turn inertia into the
# tail so snapping the cursor through 180 degrees cannot fling it across the body.
anchor=node.get_editor_property('base_bone_ref')
anchor.set_editor_property('bone_name','pelvis')
node.set_editor_property('base_bone_ref',anchor)
node.set_editor_property('simulation_space',unreal.SimulationSpace.BASE_BONE_SPACE)
node.set_editor_property('OverrideWorldGravity',unreal.Vector(0,0,-200))
settings=node.get_editor_property('sim_space_settings')
for field,value in [('world_alpha',.55),('max_angular_velocity',5.),('max_angular_acceleration',60.),('max_linear_velocity',650.),('max_linear_acceleration',900.)]:
    settings.set_editor_property(field,value)
node.set_editor_property('sim_space_settings',settings)
graph_node.set_editor_property('node',node)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(pa,False)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('AZURE_TAIL_READY')

