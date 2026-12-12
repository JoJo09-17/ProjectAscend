import unreal
L=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
A=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for path in ['/Game/Maps/Journey/L_Tianqiong','/Game/Maps/Journey/L_MirrorTideEntry']:
 assert L.load_level(path)
 for a in A.get_all_level_actors():
  if isinstance(a,unreal.StaticMeshActor) and a.get_actor_label()=='Journey_PaintedSky':
   a.modify()
   a.static_mesh_component.modify()
   a.static_mesh_component.set_collision_profile_name('NoCollision')
   a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
  if isinstance(a,unreal.PlayerStart):
   a.modify(); a.set_actor_location(unreal.Vector(0,0,180),False,True)
 assert L.save_current_level()
assert L.load_level('/Game/Maps/Journey/L_Tianqiong')
print([(a.get_actor_label(),str(a.static_mesh_component.get_collision_enabled()),str(a.static_mesh_component.get_collision_profile_name())) for a in A.get_all_level_actors() if isinstance(a,unreal.StaticMeshActor)])
