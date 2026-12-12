"""Build independent Water variants from the shipped Archer Fire particle assets (Unreal Editor)."""
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = '/Game/ArtAsset/VFX/Niagara/Archer/Water'
assets.make_directory(folder)
materials = folder + '/Materials'
assets.make_directory(materials)
emissive = u.MaterialProperty.MP_EMISSIVE_COLOR

def copy(source, dest):
    if assets.does_asset_exist(dest):
        return u.load_asset(dest)
    return assets.duplicate_asset(source.get_path_name().split('.')[0],dest)

def custom(material, code, inputs, result):
    node = edit.create_material_expression(material,u.MaterialExpressionCustom,0,0)
    pins=[]
    for key,(_,_) in inputs.items():
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    node.set_editor_property('inputs',pins)
    node.set_editor_property('code',code)
    node.set_editor_property('output_type',result)
    for key,(expr,out) in inputs.items():
        assert edit.connect_material_expressions(expr,out,node,key),key
    return node

def fire_material(material):
    if material.get_path_name().startswith(materials+'/'):
        name=material.get_name().removesuffix('_Water')
        matches=[a for a in original_materials if a.get_name()==name]
        if len(matches)!=1:raise RuntimeError(name)
        return matches[0]
    return material

def particle_material(source):
    dest=materials+'/'+source.get_name()+'_Water'
    result=copy(source,dest)
    if isinstance(source,u.MaterialInstanceConstant):
        parent=particle_material(source.get_editor_property('parent'))
        edit.set_material_instance_parent(result,parent)
        edit.update_material_instance(result)
    else:
        old=edit.get_material_property_input_node(result,emissive)
        assert old,source.get_path_name()
        if isinstance(old,u.MaterialExpressionCustom) and len(old.get_editor_property('inputs'))==1 and str(old.get_editor_property('inputs')[0].get_editor_property('input_name'))=='Lit':
            tint=old
        else:
            out=edit.get_material_property_input_node_output_name(result,emissive)
            tint=custom(result,'return Lit;',{'Lit':(old,out)},u.CustomMaterialOutputType.CMOT_FLOAT3)
        # Mint spray uses its own sRGB color and a 0.94-1 lighting range in the preview.
        tint.set_editor_property('code','return float3(.05286,.80695,.83880)*lerp(.94,1,saturate(max(Lit.r,max(Lit.g,Lit.b))));')
        assert edit.connect_material_property(tint,'',emissive)
        edit.recompile_material(result)
    assert assets.save_loaded_asset(result)
    return result

def canvas_material(water, mint=False):
    asset_name = 'M_Archer_MintCanvas' if mint else 'M_Archer_AzureCanvas'
    path=materials+'/'+asset_name
    mat = u.load_asset(path) if assets.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(asset_name,materials,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    tex=edit.create_material_expression(mat,u.MaterialExpressionTextureObjectParameter,-650,0)
    tex.set_editor_property('parameter_name','DensityBuffer')
    tex.set_editor_property('texture',u.load_asset('/Engine/EngineResources/Black'))
    uv=edit.create_material_expression(mat,u.MaterialExpressionTextureCoordinate,-650,90)
    pins={'FieldTex':(tex,''),'UV':(uv,'')}
    colors=water.get_editor_property('MintColors' if mint else 'AzureColors')
    surface=water.get_editor_property('FlipSurface')
    for k in (('Shadow','Body','Rim','Highlight','Glow') if mint else ('Shadow','Body','Rim','Highlight','Core','Glow','Speed')):
        color=colors[k.lower()]
        expr=edit.create_material_expression(mat,u.MaterialExpressionVectorParameter,-650,len(pins)*90)
        expr.set_editor_property('parameter_name',k)
        expr.set_editor_property('default_value',u.LinearColor(color.r/255,color.g/255,color.b/255,1))
        pins[k]=(expr,'')
    for k in (('Rim','MintTransparency','MintEmission') if mint else ('Transparency','Emission','Rim','AzureLineWidth','AzureLine','AzureBloom','AzureBloomRadius')):
        name='RimStrength' if k=='Rim' else k
        expr=edit.create_material_expression(mat,u.MaterialExpressionScalarParameter,-650,len(pins)*90)
        expr.set_editor_property('parameter_name',name)
        expr.set_editor_property('default_value',surface.get_editor_property(k))
        pins[name]=(expr,'')
    code="""FAzureSurface surf;
uint w,h; FieldTex.GetDimensions(w,h);
float2 texel=1.0/float2(w,h), px=ddx(UV), py=ddy(UV);
float4 fine=surf.Field(FieldTex,FieldTexSampler,UV,texel);
float4 broad=surf.Field(FieldTex,FieldTexSampler,UV,texel*3);
float2 slope=broad.xy/3+.25*fine.xy;
float norm=length(float3(slope,.65));
float facing=dot(slope,float2(.32,.94))/norm;
float thickness=1-exp(-broad.z*.62);
float distance=(fine.w-.42)/max(.001,length(float2(ddx(fine.w),ddy(fine.w))));
float lip=exp(-distance*distance/(2+3*RimStrength));
float ribbon=exp(-pow(abs(facing-.62),2)/.009)*saturate(length(slope)*1.2);
float glint=pow(saturate((dot(slope,float2(.22,.78))+.58*.65)/norm),24);
float fresnel=saturate(.84*pow(saturate(1-.65/norm),1.6)+.62*lip);
float shine=saturate(.73*ribbon+.88*glint);
float body=saturate(.66+.36*facing-.37*thickness);
float3 color=lerp(lerp(lerp(Shadow.rgb,Body.rgb,body),Rim.rgb,fresnel),Highlight.rgb,shine);
float energy=Emission*fresnel*fresnel*(.42+.58*lip);
color=lerp(color,Core.rgb,1-exp(-1.5*energy));
float edgeLight=AzureLineWidth>0?saturate(AzureLineWidth+.5-distance)*AzureLine*.01:0;
color+=(1-color)*edgeLight*Rim.rgb;
float velocity=length(Texture2DSampleLevel(FieldTex,FieldTexSampler,UV,0).rg*float2(w,h));
color=lerp(color,Speed.rgb,.2156*smoothstep(2,44,velocity));
float fade=saturate((100-Transparency)/69);
float opacity=min(.94,.44+.25*thickness+.25*fresnel+.10*shine);
opacity=(1-(1-opacity)*saturate(Transparency/31))*saturate((fine.w-.42)*3)*fade;
// Sample the crest mask at the preview's three screen-space bloom radii.
float halo=0;
[unroll] for(int i=0;i<12;i++){
    float2 dir=float2(cos(i*2.399963),sin(i*2.399963));
    float radius=AzureBloomRadius*sqrt((i+.5)/12);
    [unroll] for(int j=0;j<3;j++){
        float2 offset=(px*dir.x+py*dir.y)*radius*(j==0?.3:j==1?1:2);
        float4 f=surf.Field(FieldTex,FieldTexSampler,UV+offset,texel);
        float mask=saturate((f.w-.42)*3)*saturate(length(f.xy));
        halo+=mask*(j==2?.8:1)/12;
    }
}
float3 linearColor=pow(max((color+.055)/1.055,0),2.4);
return float4(linearColor*opacity+pow(Glow.rgb,2.2)*halo*AzureBloom*.01*fade,opacity);"""
    if mint:
        code="""FAzureSurface surf;
uint w,h; FieldTex.GetDimensions(w,h);
float2 texel=1.0/float2(w,h), px=ddx(UV), py=ddy(UV);
float2 cell=texel*max(1.,w/180.);
float support;
float4 f=surf.MintSurface(FieldTex,UV,uint2(w,h),max(1.5,cell.x*w*1.25),support);
float life=f.z, recede=1-smoothstep(.1,.9,life);
float threshold=lerp(1.8,.42,life);
f.w=lerp(f.w,min(f.w,support),recede);
if(f.w<=threshold)return 0;
f.xy*=cell/texel;
float2 gradientPx=float2(dot(f.xy,px/cell),dot(f.xy,py/cell));
float width=(f.w-threshold)/max(.001,length(gradientPx));

// Erode by a screen-space half pixel at end of life before shading the edge.
width-=.5*recede;
if(width<=0)return 0;
float contour=life*saturate((4.1*RimStrength+.9)*life-width);
// Two 9-wide box filters convolve to a triangular kernel with support [-8,8].
// Differentiate that kernel to reconstruct the same central differences as the preview.
float3 broad=0;
[loop] for(int y=-9;y<=9;y++){
    float wy=max(0,9-abs(y)), dy=.5*(max(0,9-abs(y-1))-max(0,9-abs(y+1)));
    [loop] for(int x=-9;x<=9;x++){
        float wx=max(0,9-abs(x)), dx=.5*(max(0,9-abs(x-1))-max(0,9-abs(x+1)));
        broad+=float3(dx*wy,wx*dy,wx*wy)*surf.Density(FieldTex,FieldTexSampler,UV+cell*float2(x,y));
    }
}
broad/=6561;
// A dying highlight needs a body behind it. Remove unsupported islands as a
// silhouette decision, so surviving water keeps its authored opacity.
if(recede>0 && broad.z < threshold*recede)return 0;
float2 slope=broad.xy+.09*f.xy;
float norm=length(float3(slope,.35));
float facing=dot(slope,float2(.28,.96))/norm;
float facet=saturate((facing+.44/(1+broad.z)-.12)/.105);
float gloss=life*saturate(((dot(slope,float2(.10,.87))+.48*.35)/norm-.90)/.065);
float3 color=lerp(lerp(lerp(Shadow.rgb,Body.rgb,facet),Rim.rgb,contour),Highlight.rgb,gloss);
float bright=max(.72*contour,gloss);
float shoulder=saturate(1-width/(6+3*RimStrength));
float core=1-exp(-MintEmission*pow(.78*bright+.34*shoulder+.20*gloss,2));
color+=core*(1-color)*(.45+.55*Glow.rgb);
float fade=sqrt(saturate(1-MintTransparency*.01));
float opacity=saturate(width+.5)*lerp(fade,1,bright)*fade;
return float4(pow((color+.055)/1.055,2.4)*opacity,opacity);"""
    result=custom(mat,code,pins,u.CustomMaterialOutputType.CMOT_FLOAT4)
    result.set_editor_property('include_file_paths',['/Project/ArcherAzureSurface.ush'])
    for alpha,prop in [(False,emissive),(True,u.MaterialProperty.MP_OPACITY)]:
        mask=edit.create_material_expression(mat,u.MaterialExpressionComponentMask,350,0)
        for ch in 'rgb':mask.set_editor_property(ch,not alpha)
        mask.set_editor_property('a',alpha)
        assert edit.connect_material_expressions(result,'',mask,'')
        assert edit.connect_material_property(mask,'',prop)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat)
    return mat

variants={}
for kind in ('Light','Heavy'):
    fire=u.load_asset('/Game/ArtAsset/VFX/Niagara/Archer/NS_Archer_'+kind+'Attack_Arrow')
    water=copy(fire,folder+'/NS_Archer_'+kind+'Attack_WaterArrow')
    renderers=[o for o in u.ObjectIterator(u.NiagaraRendererProperties) if o.get_path_name().startswith(water.get_path_name()+':')]
    assert renderers
    original_materials=set()
    for r in u.ObjectIterator(u.NiagaraRendererProperties):
        if not r.get_path_name().startswith(fire.get_path_name()+':'):continue
        if isinstance(r,u.NiagaraSpriteRendererProperties):original_materials.add(r.get_editor_property('material'))
        if isinstance(r,u.NiagaraMeshRendererProperties):original_materials.update(e.get_editor_property('explicit_mat') for e in r.get_editor_property('override_materials'))
    original_materials.discard(None)
    for r in renderers:
        # Capture/debug renderers are part of the original particle-to-grid writer.
        if ':NE_ParticleCapture' in r.get_path_name():continue
        if isinstance(r,u.NiagaraMeshRendererProperties):
            overrides=list(r.get_editor_property('override_materials'))
            for entry in overrides:
                original=entry.get_editor_property('explicit_mat')
                if original:
                    entry.set_editor_property('explicit_mat',particle_material(fire_material(original)))
            r.set_editor_property('override_materials',overrides)
        elif isinstance(r,u.NiagaraSpriteRendererProperties):
            original=r.get_editor_property('material')
            if original:
                r.set_editor_property('material',particle_material(fire_material(original)))
    assert assets.save_loaded_asset(water,False)
    assert u.AscendEnergyEditorLibrary.configure_projectile_canvas_capture(water)
    assert assets.save_loaded_asset(water, False)
    variants[kind]=water
elements=u.load_asset('/Game/Combat/Elements/DA_Elements')
preset_dir='/Game/ArtAsset/VFX/Fluids/Character/DA/'
azure=u.load_asset(preset_dir+'DA_FLIP_Archer_Water_Azure')
water=copy(azure,preset_dir+'DA_FLIP_Archer_Water_Mint')
water.set_editor_property('FlipLook',u.FluidNinjaFlipLook.MINT)
fire_preset=u.load_asset('/Game/ArtAsset/VFX/Fluids/Character/DA/DA_Fluid_Character_Fire')
canvas_preset=copy(fire_preset,'/Game/ArtAsset/VFX/Fluids/Character/DA/DA_Archer_WaterCanvas')
assert assets.save_loaded_asset(canvas_preset, False)
water.set_editor_property('CanvasMaterial',canvas_material(water, mint=True))
water.set_editor_property('CanvasPreset',canvas_preset)
assert assets.save_loaded_asset(water)
elements.set_editor_property('ArcherWaterPreset',water)
assert assets.save_loaded_asset(elements,False)
for name in ('Light','Heavy','Light_Volley'):
    profile=u.load_asset('/Game/Combat/Projectiles/Profiles/DA_Archer_Projectile_'+name)
    mapping=profile.get_editor_property('WorldTrailByElement')
    mapping[u.AscendElement.WATER]=variants['Heavy' if name=='Heavy' else 'Light']
    profile.set_editor_property('WorldTrailByElement',mapping)
    assert assets.save_loaded_asset(profile,False)
print('ARCHER_WATER_PARTICLE_VARIANTS_SAVED')




