"""World XY burn state replaces per-instance interpolation as the shader's authority."""
import unreal
E,L=unreal.MaterialEditingLibrary,unreal.EditorAssetLibrary
m=L.load_asset('/Game/ArtAsset/Environment/PainterlyGrass/Materials/Masters/M_Painterly_FoliageWind')
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
version=str(L.get_metadata_tag(m,'AscendCombustionVersion'))
assert version in ('3','4','5'), version
if version=='3':
    masks=[n for n in unreal.ObjectIterator(unreal.MaterialExpressionCustom) if n.get_outer()==m and str(n.get_editor_property('desc')).startswith('Ascend combustion Perlin mask:')]
    assert len(masks)==1, str(masks)
    mask=masks[0]
    with unreal.ScopedEditorTransaction('Sample combustion mask in world coordinates'):
        m.modify()
        texture=E.create_material_expression(m,unreal.MaterialExpressionTextureObjectParameter)
        texture.set_editor_property('parameter_name','BurnWorldMask')
        texture.set_editor_property('group','Combustion')
        texture.set_editor_property('texture',L.load_asset('/Engine/EngineResources/Black'))
        assert texture.get_editor_property('texture')
        rect=E.create_material_expression(m,unreal.MaterialExpressionVectorParameter)
        rect.set_editor_property('parameter_name','BurnWorldRect')
        rect.set_editor_property('default_value',unreal.LinearColor(0,0,1,1))
        rect.set_editor_property('group','Combustion')
        pos=E.create_material_expression(m,unreal.MaterialExpressionWorldPosition)
        pos.set_editor_property('world_position_shader_offset',unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
        sample=E.create_material_expression(m,unreal.MaterialExpressionCustom)
        sample.set_editor_property('desc','Ascend world burn mask: bounds checked XY, no instance interpolation')
        sample.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        sample.set_editor_property('code','''float2 uv=(Position.xy-Rect.xy)/max(Rect.zw,float2(1,1));
float inside=all(uv>=0)&&all(uv<=1);
float3 state=Texture2DSampleLevel(Mask,MaskSampler,saturate(uv),0).rgb;
return saturate(state.rg/max(state.b,1))*inside;''')
        pins=[]
        for name in ('Position','Rect','Mask'):
            p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
        sample.set_editor_property('inputs',pins)
        assert E.connect_material_expressions(pos,'',sample,'Position')
        assert E.connect_material_expressions(rect,'RGBA',sample,'Rect')
        assert E.connect_material_expressions(texture,'',sample,'Mask')
        for channel,name in [('r','Char'),('g','Glow')]:
            split=E.create_material_expression(m,unreal.MaterialExpressionComponentMask)
            for c in ('r','g','b','a'):split.set_editor_property(c,c==channel)
            assert E.connect_material_expressions(sample,'',split,'')
            assert E.connect_material_expressions(split,'',mask,name)
        E.recompile_material(m)
        L.set_metadata_tag(m,'AscendCombustionVersion','5')
        assert L.save_loaded_asset(m,False)
if version=='4':
    samples=[n for n in unreal.ObjectIterator(unreal.MaterialExpressionCustom) if n.get_outer()==m and str(n.get_editor_property('desc')).startswith('Ascend world burn mask:')]
    assert samples
    for n in samples:
        code=str(n.get_editor_property('code')).replace('return saturate(Texture2DSampleLevel(Mask,MaskSampler,saturate(uv),0).rg)*inside;', 'float3 state=Texture2DSampleLevel(Mask,MaskSampler,saturate(uv),0).rgb;\nreturn saturate(state.rg/max(state.b,1))*inside;')
        n.set_editor_property('code',code)
    E.recompile_material(m)
    L.set_metadata_tag(m,'AscendCombustionVersion','5')
    assert L.save_loaded_asset(m,False)
print('WORLD_BURN_MASK_READY' ,m.get_path_name())

