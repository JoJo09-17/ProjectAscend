import unreal
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(a,unreal.FluidNinjaCppActor):
        m=a.get_editor_property('TraceMesh');c=a.get_editor_property('NinjaLiveComponent')
        print(a.get_actor_label(),a.get_actor_location(),a.get_actor_rotation(),m.get_world_location(),m.get_world_rotation(),m.get_world_scale(),m.get_editor_property('hidden_in_game'),m.is_visible(),m.get_material(0),'running',c.get_editor_property('bEditorPreviewRunning'))
    if isinstance(a,unreal.CameraActor):print('CAMERA',a.get_actor_location(),a.get_actor_rotation(),a.get_actor_forward_vector())
material=unreal.load_asset('/Game/FluidNinjaLive/Cpp/Water2D/M_Water2D')
print('MATERIAL',material.get_editor_property('blend_mode'),material.get_editor_property('shading_model'))
