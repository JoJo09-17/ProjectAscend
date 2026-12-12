"""Upgrade foliage combustion to spatial gradient Perlin char masks and emissive rims."""
import unreal
E,L,P=unreal.MaterialEditingLibrary,unreal.EditorAssetLibrary,unreal.MaterialProperty
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
m=L.load_asset('/Game/ArtAsset/Environment/PainterlyGrass/Materials/Masters/M_Painterly_FoliageWind')
assert m
version=str(L.get_metadata_tag(m,'AscendCombustionVersion'))
assert version in ('2','3','4','5'), 'Install the base combustion branch first'
if version=='2':
    preserved={p:E.get_material_property_input_node(m,p) for p in (P.MP_WORLD_POSITION_OFFSET,P.MP_OPACITY_MASK,P.MP_NORMAL)}
    with unreal.ScopedEditorTransaction('Add Perlin burn mask and glowing rim'):
        m.modify()
        def scalar(name,value):
            n=E.create_material_expression(m,unreal.MaterialExpressionScalarParameter)
            n.set_editor_property('parameter_name',name)
            n.set_editor_property('default_value',value)
            n.set_editor_property('group','Combustion')
            return n
        scale=scalar('BurnNoiseScale',.045)
        width=scalar('BurnEdgeWidth',.065)
        strength=scalar('BurnEdgeIntensity',6.0)
        color=E.create_material_expression(m,unreal.MaterialExpressionVectorParameter)
        color.set_editor_property('parameter_name','BurnEdgeColor')
        color.set_editor_property('group','Combustion')
        color.set_editor_property('default_value',unreal.LinearColor(1,.22,.015,1))
        pos=E.create_material_expression(m,unreal.MaterialExpressionWorldPosition)
        pos.set_editor_property('world_position_shader_offset',unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
        mult=E.create_material_expression(m,unreal.MaterialExpressionMultiply)
        assert E.connect_material_expressions(pos,'',mult,'A')
        assert E.connect_material_expressions(scale,'',mult,'B')
        noise=E.create_material_expression(m,unreal.MaterialExpressionNoise)
        noise.set_editor_property('noise_function',unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX3D)
        for prop,value in [('scale',1.0),('levels',2),('quality',1),('turbulence',False),('output_min',0.0),('output_max',1.0)]:
            noise.set_editor_property(prop,value)
        assert E.connect_material_expressions(mult,'',noise,'World Position')
        time=E.create_material_expression(m,unreal.MaterialExpressionTime)
        values={}
        for name,index in [('Char',6),('Glow',7)]:
            data=E.create_material_expression(m,unreal.MaterialExpressionPerInstanceCustomData)
            data.set_editor_property('data_index',index)
            data.set_editor_property('const_default_value',0.0)
            interp=E.create_material_expression(m,unreal.MaterialExpressionVertexInterpolator)
            assert E.connect_material_expressions(data,'',interp,'')
            values[name]=interp
        mask=E.create_material_expression(m,unreal.MaterialExpressionCustom)
        mask.set_editor_property('desc','Ascend combustion Perlin mask: static char region, narrow animated rim')
        mask.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        mask.set_editor_property('code','''float c=saturate(Char);
float n=saturate(Noise);
float threshold=lerp(0.25,0.85,c);
float aa=max(fwidth(n),0.008);
float burnt=smoothstep(n-aa,n+aa,threshold)*smoothstep(0.0,0.08,c);
burnt=lerp(burnt,1.0,smoothstep(0.9,1.0,c));
float w=max(Width,aa*1.5);
float edge=(1-smoothstep(w*0.3,w,abs(n-threshold)))*saturate(Glow);
edge*=1-smoothstep(0.92,1.0,c);
edge*=0.8+0.2*sin(Time*9+n*23);
return float3(burnt,edge,n);''')
        pins=[]
        for name in ['Char','Glow','Noise','Width','Time']:
            pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
        mask.set_editor_property('inputs',pins)
        for name,node in dict(values,Noise=noise,Width=width,Time=time).items():
            assert E.connect_material_expressions(node,'',mask,name)
        for prop,code in [
            (P.MP_BASE_COLOR,'return lerp(Original,float3(0.022,0.017,0.012),saturate(BurnMask.r));'),
            (P.MP_EMISSIVE_COLOR,'return Original*(1-saturate(BurnMask.r)) + EdgeColor*max(Strength,0)*BurnMask.g;')]:
            node=E.get_material_property_input_node(m,prop)
            assert isinstance(node,unreal.MaterialExpressionCustom) and 'Ascend combustion' in str(node.get_editor_property('desc'))
            inputs=list(node.get_editor_property('inputs'))
            for name in ['BurnMask','EdgeColor','Strength']:
                pin=unreal.CustomInput();pin.set_editor_property('input_name',name);inputs.append(pin)
            node.set_editor_property('inputs',inputs)
            node.set_editor_property('code',code)
            assert E.connect_material_expressions(mask,'',node,'BurnMask')
            assert E.connect_material_expressions(color,'RGB',node,'EdgeColor')
            assert E.connect_material_expressions(strength,'',node,'Strength')
        for prop,node in preserved.items(): assert E.get_material_property_input_node(m,prop)==node
        E.recompile_material(m)
        L.set_metadata_tag(m,'AscendCombustionVersion','3')
        assert L.save_loaded_asset(m,False)
print('FOLIAGE_PERLIN_BURN_MASK_READY',m.get_path_name())

exec(compile((__import__("pathlib").Path(__file__).parent/"SetupWorldBurnMask.py").read_text(encoding="utf-8"),"SetupWorldBurnMask.py","exec"))
