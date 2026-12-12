import unreal
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world() or unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
print('WORLD', world.get_name())
for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Actor):
 for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
  mesh=c.get_editor_property('static_mesh')
  if mesh and '/PainterlyGrass/' in mesh.get_path_name():
   data=list(c.get_editor_property('per_instance_sm_custom_data')); stride=c.get_editor_property('num_custom_data_floats')
   print('GRASS',c.get_path_name(),mesh.get_path_name(),'instances',c.get_instance_count(),'bounds',mesh.get_bounds(),'stride',stride,'burning',sum(1 for i in range(c.get_instance_count()) if stride>7 and data[i*stride+7]>0), 'sample',data[:stride*2])
