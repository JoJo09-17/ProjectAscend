"""Author the two editable material instances used by the harbor clouds."""
from pathlib import Path
import unreal as u

root='/Game/Expedition/Art'
lib=u.EditorAssetLibrary
ed=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()

def asset(name,cls,factory):
    path=root+'/'+name
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,root,cls,factory())

def instance(name,parent):
    mi=asset(name,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
    if mi.get_editor_property('parent')!=parent:
        ed.set_material_instance_parent(mi,parent)
        lib.save_loaded_asset(mi,False)
    return mi

def parent(name):
    m=asset(name,u.Material,u.MaterialFactoryNew)
    ed.delete_all_material_expressions(m)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided',True)
    return m

def param(m,name,group,value,index,limits=None):
    vector=isinstance(value,tuple)
    cls=u.MaterialExpressionVectorParameter if vector else u.MaterialExpressionScalarParameter
    node=ed.create_material_expression(m,cls,-580,index*135)
    node.set_editor_property('parameter_name',name)
    node.set_editor_property('group',group)
    node.set_editor_property('sort_priority',index)
    node.set_editor_property('default_value',u.LinearColor(*value,1) if vector else value)
    if limits:
        node.set_editor_property('slider_min',limits[0])
        node.set_editor_property('slider_max',limits[1])
    return node

def link(src,pin,dest,target):
    assert ed.connect_material_expressions(src,pin,dest,target),(pin,target)

def near_cloud():
    m_path=root+'/M_TianqiongFourToneCloud'
    m=lib.load_asset(m_path) if lib.does_asset_exist(m_path) else None
    if not m or str(lib.get_metadata_tag(m,'ExpeditionCloudVersion'))!='9':
        m=parent('M_TianqiongFourToneCloud')
        values=[
            ('Density','01 Volume',1,(0,4)),('Opacity','01 Volume',1,(0,1)),
            ('NoiseScale','02 Shape',4,(.1,12)),('ShapeNoise','02 Shape',.5,(0,1.5)),
            ('DetailNoise','02 Shape',.22,(0,1)),('EdgeWidth','02 Shape',.26,(.01,.8)),
            ('EdgeErosion','02 Shape',.22,(0,1)),('ErosionScale','02 Shape',7,(1,16)),
            ('FlowSpeed','07 Edge Motion',60,(0,220)),('FlowDirection','07 Edge Motion',25,(0,360)),
            ('ShadowStrength','03 Lighting',.57,(0,2)),
            ('ShadowColor','04 Palette',(.23,.36,.54),None),('LowMidColor','04 Palette',(.40,.57,.71),None),
            ('HighMidColor','04 Palette',(.72,.82,.86),None),('HighlightColor','04 Palette',(1,.95,.81),None),
            ('LowThreshold','05 Bands',.20,(0,1)),('MidThreshold','05 Bands',.46,(0,1)),
            ('HighThreshold','05 Bands',.73,(0,1)),('BandSoftness','05 Bands',1,(0,4)),
            ('RaySteps','06 Quality',36,(8,96))]
        ray=ed.create_material_expression(m,u.MaterialExpressionCustom)
        inputs=[]
        for name in ['Ray','GameTime','VolumeExtent']+[v[0] for v in values]:
            pin=u.CustomInput();pin.set_editor_property('input_name',name);inputs.append(pin)
        ray.set_editor_property('inputs',inputs)
        ray.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT4)
        ray.set_editor_property('code',Path(__file__).with_name('ExpeditionCloud.hlsl').read_text(encoding='utf8'))
        link(ed.create_material_expression(m,u.MaterialExpressionCameraVectorWS,-580,-125),'',ray,'Ray')
        link(ed.create_material_expression(m,u.MaterialExpressionTime,-580,-255),'',ray,'GameTime')
        link(ed.create_material_expression(m,u.MaterialExpressionObjectBounds,-580,-385),'',ray,'VolumeExtent')
        for i,(name,group,value,limits) in enumerate(values):
            link(param(m,name,group,value,i,limits),'',ray,name)
        for i,prop in enumerate((u.MaterialProperty.MP_EMISSIVE_COLOR,u.MaterialProperty.MP_OPACITY)):
            mask=ed.create_material_expression(m,u.MaterialExpressionComponentMask,260,160*i)
            for ch in 'rgba':mask.set_editor_property(ch,(ch=='a')==bool(i))
            link(ray,'',mask,'');assert ed.connect_material_property(mask,'',prop)
        ed.recompile_material(m)
        lib.set_metadata_tag(m,'ExpeditionCloudVersion','9')
        assert lib.save_loaded_asset(m,False)
    return instance('MI_TianqiongFourToneCloud',m)

def far_cloud(tex):
    path=root+'/M_ExpeditionBakedClouds'
    m=lib.load_asset(path) if lib.does_asset_exist(path) else None
    if not m or str(lib.get_metadata_tag(m,'ExpeditionHorizonVersion'))!='1':
        m=parent('M_ExpeditionBakedClouds')
        sample=ed.create_material_expression(m,u.MaterialExpressionTextureSampleParameterCube,-200,0)
        sample.set_editor_property('parameter_name','CloudCubemap')
        sample.set_editor_property('group','01 Horizon')
        sample.set_editor_property('texture',tex)
        sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        ray=ed.create_material_expression(m,u.MaterialExpressionCameraVectorWS,-680,-160)
        neg=ed.create_material_expression(m,u.MaterialExpressionMultiply,-440,-160)
        neg.set_editor_property('const_b',-1)
        link(ray,'',neg,'A');link(neg,'',sample,'UVs')
        tint=param(m,'Tint','01 Horizon',(1,1,1),1)
        opacity=param(m,'Opacity','01 Horizon',1,2,(0,1))
        brightness=param(m,'Brightness','01 Horizon',1,3,(0,4))
        def mul(a,pin,b,x,y):
            n=ed.create_material_expression(m,u.MaterialExpressionMultiply,x,y)
            link(a,pin,n,'A');link(b,'',n,'B');return n
        color=mul(mul(sample,'RGB',tint,60,0),'',brightness,260,0)
        inv=ed.create_material_expression(m,u.MaterialExpressionOneMinus,60,200);link(sample,'A',inv,'')
        alpha=mul(inv,'',opacity,260,200)
        assert ed.connect_material_property(color,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
        assert ed.connect_material_property(alpha,'',u.MaterialProperty.MP_OPACITY)
        ed.recompile_material(m)
        lib.set_metadata_tag(m,'ExpeditionHorizonVersion','1')
        assert lib.save_loaded_asset(m,False)
    return instance('MI_ExpeditionBakedClouds',m)

def bind_harbor():
    level=u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    assert not level.is_in_play_in_editor() and level.load_level('/Game/Expedition/Maps/L_SkyHarbor')
    near=near_cloud()
    far=far_cloud(lib.load_asset(root+'/TC_TianqiongCloudHorizon'))
    counts=[0,0]
    for a in actors.get_all_level_actors():
        if not isinstance(a,u.StaticMeshActor):continue
        comp=a.static_mesh_component
        if a.actor_has_tag('ExpeditionCloudHorizon'):
            comp.set_material(0,far);counts[1]+=1
        elif comp.get_material(0) in (near,near.get_editor_property('parent')):
            comp.set_material(0,near);counts[0]+=1
    assert counts==[5,1],counts
    assert level.save_current_level()
    print('Cloud instances bound:',counts)
if __name__=='__main__':
    bind_harbor()
