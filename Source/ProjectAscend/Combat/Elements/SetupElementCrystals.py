"""Create five editable crystal Blueprints and place one of each near DevelopmentMap's spawn."""
import unreal

lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
if world.get_name()!='DevelopmentMap':
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
    assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/Maps/DevelopmentMap')
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
folder='/Game/Combat/Elements/Crystals'
matpath=folder+'/M_ElementCrystal'
material=unreal.load_asset(matpath) if lib.does_asset_exist(matpath) else None
if material is None:
    material=tools.create_asset('M_ElementCrystal',folder,unreal.Material,unreal.MaterialFactoryNew())
    color=unreal.MaterialEditingLibrary.create_material_expression(material,unreal.MaterialExpressionVectorParameter,-450,0)
    color.set_editor_property('parameter_name','ElementColor')
    unreal.MaterialEditingLibrary.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
    glow=unreal.MaterialEditingLibrary.create_material_expression(material,unreal.MaterialExpressionMultiply,-180,140)
    glow.set_editor_property('const_b',.4)
    unreal.MaterialEditingLibrary.connect_material_expressions(color,'',glow,'A')
    unreal.MaterialEditingLibrary.connect_material_property(glow,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    roughness=unreal.MaterialEditingLibrary.create_material_expression(material,unreal.MaterialExpressionConstant,-180,300)
    roughness.set_editor_property('r',.18)
    unreal.MaterialEditingLibrary.connect_material_property(roughness,'',unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(material)
    assert lib.save_loaded_asset(material)

starts=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.PlayerStart)]
assert starts,'DevelopmentMap requires a PlayerStart'
start=starts[0].get_actor_location()
existing={a.get_actor_label():a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendElementCrystal)}
ui=unreal.load_asset('/Game/UI/Elements/DA_ElementUI')
styles=ui.get_editor_property('styles') if ui else {}
fallback=[(.35,.88,.69),(.73,.56,1),(.37,.72,1),(1,.48,.33),(.88,.73,.40)]
report=[]
for index,name in enumerate(('Wind','Thunder','Water','Fire','Earth')):
    element=getattr(unreal.AscendElement,name.upper())
    color=styles[element].get_editor_property('color') if element in styles else unreal.LinearColor(*fallback[index],1)
    mipath=folder+'/MI_Crystal_'+name
    mi=unreal.load_asset(mipath) if lib.does_asset_exist(mipath) else tools.create_asset('MI_Crystal_'+name,folder,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi,material)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi,'ElementColor',color)
    assert lib.save_loaded_asset(mi,only_if_is_dirty=False)
    bppath='/Game/Blueprints/Elements/BP_ElementCrystal_'+name
    if lib.does_asset_exist(bppath): bp=unreal.load_asset(bppath)
    else:
        factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.AscendElementCrystal)
        bp=tools.create_asset('BP_ElementCrystal_'+name,'/Game/Blueprints/Elements',unreal.Blueprint,factory)
    bp.modify()
    cdo=unreal.get_default_object(bp.generated_class())
    for key,value in dict(element=element,crystal_color=color,crystal_material=mi,interaction_radius=220.).items():cdo.set_editor_property(key,value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert lib.save_loaded_asset(bp,only_if_is_dirty=False)
    label='Element Crystal - '+name
    if label not in existing:
        location=unreal.Vector(start.x-700,start.y+(index-2)*340,start.z)
        ignored=[a for a in actors.get_all_level_actors() if isinstance(a,(unreal.Pawn,unreal.AscendElementCrystal))]
        hit=unreal.SystemLibrary.line_trace_single(world,location+unreal.Vector(0,0,800),location-unreal.Vector(0,0,1500),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignored,unreal.DrawDebugTrace.NONE,True).to_tuple()
        assert hit[0],'No ground under crystal '+name
        location.z=hit[5].z+2
        actor=actors.spawn_actor_from_class(bp.generated_class(),location)
        assert actor
        actor.set_actor_label(label)
        actor.set_folder_path('Elements/Selection Crystals')
    else: actor=existing[label]
    report.append((label,str(actor.get_actor_location())))
profile=unreal.load_asset('/Game/Combat/Elements/DA_Elements')
profile.set_editor_property('initial_affinity',10.)
assert lib.save_loaded_asset(profile,only_if_is_dirty=False)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
print('ELEMENT_CRYSTALS_READY',report)
