"""Install scene-only fire/smoke assets and an additive foliage burn material branch. Run in editor."""
import json
import shutil
from pathlib import Path
import unreal

E, L, P = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal.MaterialProperty
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root = Path(unreal.Paths.project_dir())
folder = '/Game/Environment'
L.make_directory(folder)
particles=unreal.AscendSceneParticleEditor.build_source_system()
assert particles, 'Scene particle driver build failed'
assert L.save_loaded_asset(particles,False)
source_path=folder+'/M_SceneFluidSource'
if not L.does_asset_exist(source_path):
    source=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_SceneFluidSource',folder,unreal.Material,unreal.MaterialFactoryNew())
    source.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ADDITIVE)
    source.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    source.set_editor_property('allow_negative_emissive_color',True)
    uv=E.create_material_expression(source,unreal.MaterialExpressionTextureCoordinate)
    params={}
    for name in ['SourceUVRadius','VelocityDensity']:
        node=E.create_material_expression(source,unreal.MaterialExpressionVectorParameter)
        node.set_editor_property('parameter_name',name)
        node.set_editor_property('default_value',unreal.LinearColor(.5,.5,.05,0) if name=='SourceUVRadius' else unreal.LinearColor(0,0,0,0))
        params[name]=node
    stamp=E.create_material_expression(source,unreal.MaterialExpressionCustom)
    stamp.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    stamp.set_editor_property('code','float d=length(UV-SourceUVRadius.xy)/max(SourceUVRadius.z,0.001); float m=1-smoothstep(0.25,1.0,d); return VelocityDensity.xyz*m;')
    pins=[]
    for name in ['UV','SourceUVRadius','VelocityDensity']:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    stamp.set_editor_property('inputs',pins)
    assert E.connect_material_expressions(uv,'',stamp,'UV')
    for name,node in params.items(): assert E.connect_material_expressions(node,'RGB',stamp,name)
    assert E.connect_material_property(stamp,'',P.MP_EMISSIVE_COLOR)
    alpha=E.create_material_expression(source,unreal.MaterialExpressionConstant)
    alpha.set_editor_property('r',1.0)
    assert E.connect_material_property(alpha,'',P.MP_OPACITY)
    E.recompile_material(source)
    assert L.save_loaded_asset(source,False)
copies = {
 'DA_SceneFire': '/Game/FluidNinjaLive/Presets/DA_Usecase_Bonfire1',
 'DA_SceneSmoke': '/Game/FluidNinjaLive/Presets/DA_NinjaLive_Smoke1',
 'MI_SceneFire': '/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_002',
 'MI_SceneSmoke': '/Game/FluidNinjaLive/OutputMaterials/Instance_Examples/MI_SmokeTest_v1',
}
assets = {}
for name, source in copies.items():
    dest = folder + '/' + name
    assets[name] = L.load_asset(dest) if L.does_asset_exist(dest) else L.duplicate_asset(source, dest)
    assert assets[name], source
    assert L.save_loaded_asset(assets[name], False)
if str(L.get_metadata_tag(assets['DA_SceneFire'], 'AscendSceneSources')) != '1':
    # Stock demo presets emit their own density texture, and the smoke example is emissive blue.
    # Scene canvases must stay empty until an explicit world source emits into them.
    black=unreal.load_asset('/Game/FluidNinjaLive/Core/Assets/T_Black')
    assert black
    for name in ('DA_SceneFire','DA_SceneSmoke'):
        preset=assets[name]
        for prop,value in [('density_texture',black),('input_feedback',1.0),('flow_feedback',.94),('brush_hardness',.5),('velo_offset_y',.06),('density_txt_mult',1.0)]:
            preset.set_editor_property(prop,value)
        L.set_metadata_tag(preset,'AscendSceneSources','1')
        assert L.save_loaded_asset(preset,False)
    for name,colors,mult in [('MI_SceneFire',[(2,.18,.008),(.03,.005,.001),(3,.8,.02)],3.0),('MI_SceneSmoke',[(.045,.04,.035),(.09,.08,.07),(.02,.02,.02)],1.0)]:
        m=assets[name]
        for i,color in enumerate(colors,1): E.set_material_instance_vector_parameter_value(m,'Color '+str(i),unreal.LinearColor(*color,1))
        for param,value in [('ColorMult',mult),('AlphaMult',3.0),('AlphaPow',.8),('FlowDensityMult',1.0),('CameraFadeDistance',80.0),('CameraFadeOffset',0.0)]:
            E.set_material_instance_scalar_parameter_value(m,param,value)
        assert L.save_loaded_asset(m,False)
path = folder + '/DA_Environment'
profile = L.load_asset(path) if L.does_asset_exist(path) else None
if not profile:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendEnvironmentProfile)
    profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_Environment', folder, unreal.AscendEnvironmentProfile, factory)
    for prop, name in [('fire_preset','DA_SceneFire'),('smoke_preset','DA_SceneSmoke'),('fire_material','MI_SceneFire'),('smoke_material','MI_SceneSmoke')]:
        profile.set_editor_property(prop, assets[name])
    assert L.save_loaded_asset(profile, False)

material_path = '/Game/ArtAsset/Environment/PainterlyGrass/Materials/Masters/M_Painterly_FoliageWind'
if not str(L.get_metadata_tag(profile,'AscendParticleSources')):
    profile.set_editor_property('particle_system',particles)
    profile.set_editor_property('particle_radius',24.0)
    profile.set_editor_property('particle_density',.18)
    L.set_metadata_tag(profile,'AscendParticleSources','2')
    assert L.save_loaded_asset(profile,False)
elif str(L.get_metadata_tag(profile,'AscendParticleSources')) == '1':
    # Migrate the initial overly strong multi-particle input without touching authored values.
    if abs(profile.get_editor_property('particle_density')-.65)<.001:
        profile.set_editor_property('particle_density',.18)
    L.set_metadata_tag(profile,'AscendParticleSources','2')
    assert L.save_loaded_asset(profile,False)
if str(L.get_metadata_tag(profile,'AscendParticleSources')) == '2':
    if abs(profile.get_editor_property('particle_lifetime')-.45)<.001:
        profile.set_editor_property('particle_lifetime',.75)
    L.set_metadata_tag(profile,'AscendParticleSources','3')
    assert L.save_loaded_asset(profile,False)
material = L.load_asset(material_path)
assert material
tag = 'AscendCombustionVersion'
if str(L.get_metadata_tag(material, tag)) not in ('1','2','3','4','5'):
    assert L.save_loaded_asset(material, False)
    backup = root / 'Backup/EnvironmentCombustion/M_Painterly_FoliageWind.uasset'
    backup.parent.mkdir(parents=True, exist_ok=True)
    if not backup.exists():
        shutil.copy2(root / ('Content/' + material_path.removeprefix('/Game/') + '.uasset'), backup)
    unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).close_all_editors_for_asset(material)
    preserved = {p: E.get_material_property_input_node(material, p) for p in (P.MP_WORLD_POSITION_OFFSET, P.MP_OPACITY_MASK, P.MP_NORMAL)}
    with unreal.ScopedEditorTransaction('Add foliage combustion appearance'):
        material.modify()
        values = {}
        for name, index in [('Char', 6), ('Glow', 7)]:
            data = E.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData)
            data.set_editor_property('data_index', index)
            data.set_editor_property('const_default_value', 0.0)
            interp = E.create_material_expression(material, unreal.MaterialExpressionVertexInterpolator)
            assert E.connect_material_expressions(data, '', interp, '')
            values[name] = interp
        for prop, code in [
            (P.MP_BASE_COLOR, 'return lerp(Original, float3(0.025,0.018,0.012), saturate(Char));'),
            (P.MP_EMISSIVE_COLOR, 'return Original * (1-saturate(Char)) + float3(2.5,0.25,0.015)*saturate(Glow);')]:
            original = E.get_material_property_input_node(material, prop)
            output = E.get_material_property_input_node_output_name(material, prop)
            assert original, str(prop)
            custom = E.create_material_expression(material, unreal.MaterialExpressionCustom)
            custom.set_editor_property('desc', 'Ascend combustion: custom data 6 char, 7 ember; independent of wind')
            custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            custom.set_editor_property('code', code)
            inputs=[]
            for name in ['Original','Char','Glow']:
                pin=unreal.CustomInput(); pin.set_editor_property('input_name', name); inputs.append(pin)
            custom.set_editor_property('inputs',inputs)
            assert E.connect_material_expressions(original,output,custom,'Original')
            for name, node in values.items(): assert E.connect_material_expressions(node,'',custom,name)
            assert E.connect_material_property(custom,'',prop)
        for prop, original in preserved.items(): assert E.get_material_property_input_node(material,prop)==original
        E.recompile_material(material)
        L.set_metadata_tag(material,tag,'1')
        assert L.save_loaded_asset(material,False)
# Upgrade the existing branch in place; never wrap it again or restore an old asset backup.
if str(L.get_metadata_tag(material,tag)) == '1':
    with unreal.ScopedEditorTransaction('Remove uniform red foliage glow'):
        material.modify()
        for prop,code in [
            (P.MP_BASE_COLOR,'float c=saturate(Char); float3 dry=Original*float3(0.48,0.36,0.20); return lerp(lerp(Original,dry,smoothstep(0.0,0.35,c)),float3(0.018,0.016,0.012),smoothstep(0.25,1.0,c));'),
            (P.MP_EMISSIVE_COLOR,'return Original * (1-saturate(Char));')]:
            node=E.get_material_property_input_node(material,prop)
            assert isinstance(node,unreal.MaterialExpressionCustom) and 'Ascend combustion' in str(node.get_editor_property('desc'))
            node.set_editor_property('code',code)
        E.recompile_material(material)
        L.set_metadata_tag(material,tag,'2')
        assert L.save_loaded_asset(material,False)
exec((root/'Scripts/SetupFoliageBurnMask.py').read_text(encoding='utf-8'),{})
exec((root/'Scripts/SetupSceneEffectBlueprints.py').read_text(encoding='utf-8-sig'),{})
report={'profile':profile.get_path_name(),'scene_assets':{k:v.get_path_name() for k,v in assets.items()},'foliage_material':material.get_path_name(),'custom_data_slots':[6,7]}
(root/'Saved/EnvironmentCombustion').mkdir(parents=True,exist_ok=True)
(root/'Saved/EnvironmentCombustion/setup.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('ENVIRONMENT_COMBUSTION_SETUP',json.dumps(report))
