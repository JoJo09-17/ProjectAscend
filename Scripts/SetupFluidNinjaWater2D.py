"""Create new water-only assets and a dedicated demo; never overwrite existing assets."""
import unreal

ROOT='/Game/FluidNinjaLive/Cpp/Water2D'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(ROOT)

def asset(name, cls, factory):
    path=ROOT+'/'+name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path), False
    return tools.create_asset(name,ROOT,cls,factory), True

material,new=asset('M_Water2D',unreal.Material,unreal.MaterialFactoryNew())
if new:
    material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided',True)
    tex=lib.create_material_expression(material,unreal.MaterialExpressionTextureSampleParameter2D,-700,0)
    tex.set_editor_property('parameter_name','WaterState')
    tex.set_editor_property('texture',unreal.load_asset('/Game/FluidNinjaLive/Core/Assets/T_Black'))
    color=lib.create_material_expression(material,unreal.MaterialExpressionVectorParameter,-700,160)
    color.set_editor_property('parameter_name','WaterColor')
    color.set_editor_property('default_value',unreal.LinearColor(0.025,0.3,0.65,1))
    opacity=lib.create_material_expression(material,unreal.MaterialExpressionScalarParameter,-700,320)
    opacity.set_editor_property('parameter_name','WaterOpacity')
    opacity.set_editor_property('default_value',0.85)
    uv=lib.create_material_expression(material,unreal.MaterialExpressionTextureCoordinate,-700,480)
    custom=lib.create_material_expression(material,unreal.MaterialExpressionCustom,-350,0)
    custom.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    inputs=[]
    for name in ['State','Color','Opacity','UV']:
        pin=unreal.CustomInput()
        pin.set_editor_property('input_name',name)
        inputs.append(pin)
    custom.set_editor_property('inputs',inputs)
    custom.set_editor_property('code', '''
float mass=saturate(State.r);
float edge=saturate((abs(ddx(mass))+abs(ddy(mass)))*3);
float border=1-smoothstep(0.006,0.012,min(min(UV.x,1-UV.x),min(UV.y,1-UV.y)));
float solid=max(saturate(State.a),border);
float3 water=Color.rgb*(0.65+0.35*mass)+edge*float3(0.25,0.4,0.45);
return float4(lerp(water,float3(0.15,0.18,0.22),solid),max(smoothstep(0.01,0.15,mass)*Opacity,solid));
''')
    for node,out,pin in [(tex,'RGBA','State'),(color,'','Color'),(opacity,'','Opacity'),(uv,'','UV')]:
        assert lib.connect_material_expressions(node,out,custom,pin)
    rgb=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask,0,0)
    for p in ['r','g','b']: rgb.set_editor_property(p,True)
    rgb.set_editor_property('a',False)
    alpha=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask,0,160)
    for p in ['r','g','b']: alpha.set_editor_property(p,False)
    alpha.set_editor_property('a',True)
    assert lib.connect_material_expressions(custom,'',rgb,'')
    assert lib.connect_material_expressions(custom,'',alpha,'')
    assert lib.connect_material_property(rgb,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
    lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)

presets=[]
for name,rect,obstacles in [
    ('DA_Water2D_DamBreak',(0.06,0.18,0.38,0.94),[]),
    ('DA_Water2D_FallingBlob',(0.30,0.08,0.65,0.38),[]),
    ('DA_Water2D_Obstacles',(0.10,0.06,0.70,0.26),[(0.15,0.48,0.60,0.55),(0.65,0.72,0.90,0.79)])]:
    factory=unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class',unreal.FluidNinjaWaterPreset)
    preset,new=asset(name,unreal.FluidNinjaWaterPreset,factory)
    if new:
        preset.set_editor_property('InitialWaterRect',unreal.Vector4(*rect))
        preset.set_editor_property('SolidRects',[unreal.Vector4(*r) for r in obstacles])
        assert unreal.EditorAssetLibrary.save_loaded_asset(preset)
    presets.append(preset)

factory=unreal.BlueprintFactory()
factory.set_editor_property('parent_class',unreal.FluidNinjaCppActor)
bp,new=asset('BP_Water2D',unreal.Blueprint,factory)
if new:
    default=unreal.get_default_object(bp.generated_class())
    default.set_editor_property('SimActivatedByPawnProximity',False)
    default.set_editor_property('ShowTraceMeshInEditor',True)
    default.set_editor_property('TraceMeshSize',unreal.Vector(6,6,1))
    component=default.get_editor_property('NinjaLiveComponent')
    component.set_editor_property('SimulationMode',unreal.FluidNinjaSimulationMode.SIDE_VIEW_WATER)
    component.set_editor_property('WaterPreset',presets[0])
    component.set_editor_property('bEditorPreviewBrush',False)
    component.set_editor_property('bEnableEditorPreview',False)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp)

map_path=ROOT+'/NinjaLive_Water2D_Demo'
if not unreal.EditorAssetLibrary.does_asset_exist(map_path):
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for index,preset in enumerate(presets):
        actor=editor.spawn_actor_from_class(bp.generated_class(),unreal.Vector((index-1)*700,0,0))
        actor.set_actor_label(['Water_DamBreak','Water_FallingBlob','Water_Obstacles'][index])
        component=actor.get_editor_property('NinjaLiveComponent')
        component.set_editor_property('WaterPreset',preset)
        component.set_editor_property('bEnableEditorPreview',True)
    camera=editor.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(0,0,1500),unreal.Rotator(pitch=-90,yaw=-90,roll=0))
    camera.set_actor_label('Water_Demo_Camera')
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,map_path)
unreal.log('FLUIDNINJA_WATER_ASSETS_READY')
