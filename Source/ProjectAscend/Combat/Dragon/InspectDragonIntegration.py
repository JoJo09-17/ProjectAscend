import unreal
for path in ['/Game/Blueprints/BP_AscendEnemy','/Game/Blueprints/AI/BP_Saber','/Game/Blueprints/AI/BP_ElementalDragon']:
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(bp.generated_class())
    print('BP',path)
    for prop in ['ability_set','default_attributes','death_ability_tag','dragon_profile']:
        try: print(prop,cdo.get_editor_property(prop))
        except: pass
    for c in cdo.get_components_by_class(unreal.ActorComponent):
        print('COMP',c.get_name(),c.get_class().get_name())
        if isinstance(c,unreal.SceneComponent): print('TRANSFORM',c.get_editor_property('relative_rotation'),c.get_editor_property('relative_location'))
        if isinstance(c,unreal.AscendMeleeCombatComponent): print('COMBAT',c.profile)
    subsystem=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
        data=unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle)
        obj=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)
        if isinstance(obj,unreal.WidgetComponent):
            print('WIDGET',obj.get_name(),obj.get_editor_property('widget_class'),obj.get_editor_property('relative_location'),obj.get_editor_property('draw_size'),obj.get_editor_property('space'))
print('ROTATOR_POSITIONAL',unreal.Rotator(0,-90,0))
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(a,unreal.AscendElementalDragon):
        print('PLACED',a.get_path_name(),a.get_actor_rotation(),a.get_component_by_class(unreal.SkeletalMeshComponent).get_editor_property('relative_rotation'))
        mesh=a.get_component_by_class(unreal.SkeletalMeshComponent)
        for key in ['skeletal_mesh_asset','anim_class','animation_mode','relative_scale3d','relative_location','animation_data']:
            print('PLACED_MESH',key,mesh.get_editor_property(key))
        print('ACTOR_SCALE',a.get_actor_scale3d())
        p=a.get_actor_location()
        result=unreal.SystemLibrary.line_trace_single(a,p+unreal.Vector(0,0,500),p-unreal.Vector(0,0,1000),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[a],unreal.DrawDebugTrace.NONE,True)
        print('GROUND_TRACE',result)
        print('GROUND_RESULT',result.to_tuple())
