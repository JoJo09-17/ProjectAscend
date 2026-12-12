"""Install scene-native elements and travel-platform art; preserve gameplay DA tuning."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
L = unreal.EditorAssetLibrary
M = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
VERSION = 'SkyCityNativePresentation.v3'


def load(path):
    value = unreal.load_asset(path)
    assert value, path
    return value


def save(value):
    assert L.save_loaded_asset(value, only_if_is_dirty=False)


def missing_set(obj, field, value):
    if not obj.get_editor_property(field):
        obj.set_editor_property(field, value)
        return True
    return False


def import_asset(name, folder, source, mesh=False):
    path = folder + '/' + name
    if L.does_asset_exist(path):
        return load(path)
    L.make_directory(folder)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=folder, destination_name=name,
                           automated=True, replace_existing=False, save=True).items():
        task.set_editor_property(key, value)
    if mesh:
        options = unreal.FbxImportUI()
        options.set_editor_property('import_mesh', True)
        options.set_editor_property('import_materials', False)
        options.set_editor_property('import_textures', False)
        options.set_editor_property('import_as_skeletal', False)
        options.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
        data = options.get_editor_property('static_mesh_import_data')
        data.set_editor_property('combine_meshes', True)
        data.set_editor_property('auto_generate_collision', False)
        data.set_editor_property('generate_lightmap_u_vs', False)
        task.set_editor_property('options', options)
    TOOLS.import_asset_tasks([task])
    return load(path)


def platform_surface():
    folder = '/Game/Roguelike/Elements/Presentation'
    path = folder + '/M_TravelPaintedStone'
    if L.does_asset_exist(path):
        return load(path)
    L.make_directory(folder)
    result = TOOLS.create_asset('M_TravelPaintedStone', folder, unreal.Material, unreal.MaterialFactoryNew())
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    tint = M.create_material_expression(result, unreal.MaterialExpressionVectorParameter, -600, 0)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', unreal.LinearColor(.3, .28, .22, 1.))
    texture = M.create_material_expression(result, unreal.MaterialExpressionTextureSampleParameter2D, -600, -250)
    texture.set_editor_property('parameter_name', 'PaintedTexture')
    texture.set_editor_property('texture', load('/Game/ArtAsset/Scene/SkyCityMaterials/Textures/T_SkyCity_PaintedStone'))
    multiply = M.create_material_expression(result, unreal.MaterialExpressionMultiply, -250, 0)
    assert M.connect_material_expressions(tint, '', multiply, 'A')
    assert M.connect_material_expressions(texture, 'RGB', multiply, 'B')
    assert M.connect_material_property(multiply, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    M.recompile_material(result)
    save(result)
    return result


def material(name, color, opacity=.45, glow=.3, kind='flow'):
    path = '/Game/Roguelike/Elements/Presentation/' + name
    if L.does_asset_exist(path):
        existing = load(path)
        # Repair the initial HLSL reserved identifier without resetting artist tuning.
        repaired = False
        for node in unreal.ObjectIterator(unreal.MaterialExpressionCustom):
            if node.get_outer() == existing and 'float line=' in str(node.get_editor_property('code')):
                code = str(node.get_editor_property('code')).replace('float line=', 'float runeAlpha=').replace('Opacity*line*', 'Opacity*runeAlpha*')
                node.set_editor_property('code', code)
                repaired = True
        if repaired:
            M.recompile_material(existing)
            save(existing)
        return existing
    L.make_directory('/Game/Roguelike/Elements/Presentation')
    result = TOOLS.create_asset(name, '/Game/Roguelike/Elements/Presentation', unreal.Material, unreal.MaterialFactoryNew())
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    result.set_editor_property('two_sided', True)

    def scalar(label, default, x, y):
        node = M.create_material_expression(result, unreal.MaterialExpressionScalarParameter, x, y)
        node.set_editor_property('parameter_name', label)
        node.set_editor_property('default_value', default)
        return node

    tint = M.create_material_expression(result, unreal.MaterialExpressionVectorParameter, -850, -250)
    tint.set_editor_property('parameter_name', 'Color')
    tint.set_editor_property('default_value', unreal.LinearColor(*color, 1.))
    strength = scalar('Glow', glow, -850, -100)
    emission = M.create_material_expression(result, unreal.MaterialExpressionMultiply, -300, -200)
    assert M.connect_material_expressions(tint, '', emission, 'A')
    assert M.connect_material_expressions(strength, '', emission, 'B')
    assert M.connect_material_property(emission, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    uv = M.create_material_expression(result, unreal.MaterialExpressionTextureCoordinate, -1100, 160)
    time = M.create_material_expression(result, unreal.MaterialExpressionTime, -1100, 300)
    alpha = scalar('Opacity', opacity, -1100, 440)
    pulse = scalar('Pulse', 0., -1100, 580)
    seal = scalar('Sealed', 0., -1100, 720)
    shader = M.create_material_expression(result, unreal.MaterialExpressionCustom, -430, 180)
    shader.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for label in ('UV', 'Time', 'Opacity', 'Pulse', 'Sealed'):
        entry = unreal.CustomInput()
        entry.set_editor_property('input_name', label)
        inputs.append(entry)
    shader.set_editor_property('inputs', inputs)
    codes = {
        'water': 'float edge=1-smoothstep(.68,1,length((UV-.5)*2)); float r=.84+.16*sin((length(UV-.5)*52)-Time*4); return saturate(Opacity*edge*r);',
        'beam': 'float edge=pow(saturate(1-abs(UV.x-.5)*2),2); return saturate(Opacity*edge*(1-smoothstep(.6,1,UV.y)));',
        'rune': 'float2 p=(UV-.5)*2; float r=length(p); float ring=1-smoothstep(.018,.035,abs(r-.9)); float inner=1-smoothstep(.01,.022,abs(r-.68)); float spoke=(1-smoothstep(.015,.028,min(abs(p.x),abs(p.y))))*smoothstep(.7,.76,r)*(1-smoothstep(.94,.98,r)); float runeAlpha=saturate(ring+inner*.55+spoke); return saturate(Opacity*runeAlpha*(.85+.15*sin(Time*2))*(1+.25*Pulse)*(1-.6*Sealed));',
        'flow': 'return saturate(Opacity*(.8+.2*sin(UV.x*22-Time*3))*(.65+.35*sin(UV.y*3.14159)));',
    }
    shader.set_editor_property('code', codes[kind])
    for node, label in [(uv, 'UV'), (time, 'Time'), (alpha, 'Opacity'), (pulse, 'Pulse'), (seal, 'Sealed')]:
        assert M.connect_material_expressions(node, '', shader, label)
    assert M.connect_material_property(shader, '', unreal.MaterialProperty.MP_OPACITY)
    M.recompile_material(result)
    save(result)
    return result


platform = import_asset('SM_SkyCity_TravelDais', '/Game/ArtAsset/Scene/Architecture',
                        ROOT / 'Content/ArtAsset/Scene/Architecture/Source/SM_SkyCity_TravelDais.fbx', True)
if L.get_metadata_tag(platform, 'TraversalMaterials') != VERSION:
    painted_surface = platform_surface()
    manifest = json.loads((ROOT / 'Content/ArtAsset/Scene/Architecture/Source/SM_SkyCity_TravelDais.json').read_text())
    for i, slot in enumerate(manifest['materials']):
        parent = load('/Game/ArtAsset/Scene/SkyCityMaterials/MI_SkyCity_' + slot)
        name = 'MI_TravelDais_' + slot
        folder = '/Game/Roguelike/Elements/Presentation'
        L.make_directory(folder)
        if L.does_asset_exist(folder + '/' + name):
            surface = load(folder + '/' + name)
        else:
            surface = TOOLS.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            tint = M.get_material_instance_vector_parameter_value(parent, 'Tint')
            factor = .38 if slot.startswith('Stone') else .58
            M.set_material_instance_vector_parameter_value(surface, 'Tint',
                unreal.LinearColor(tint.r * factor, tint.g * factor, tint.b * factor, 1.))
        M.set_material_instance_parent(surface, painted_surface)
        save(surface)
        platform.set_material(i, surface)
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).remove_collisions(platform)
    L.set_metadata_tag(platform, 'TraversalMaterials', VERSION)
    save(platform)

audio = {suffix: import_asset('S_SkyCityPortal' + suffix, '/Game/ArtAsset/Scene/Audio',
                             ROOT / ('Content/ArtAsset/Scene/Audio/Source/S_SkyCityPortal' + suffix + '.wav'))
         for suffix in ('Ready', 'Travel')}
materials = {
    'Water': material('M_WaterRibbon', (.07, .38, .56), .48, .8),
    'WaterPatch': material('M_WaterPatch', (.06, .32, .43), .52, .65, 'water'),
    'Wind': material('M_WindStreamline', (.53, .79, .71), .28, .7),
    'Thunder': material('M_ThunderArc', (.66, .46, .91), .85, 2.),
    'Rune': material('M_SkyCityTravelRune', (.08, .55, .46), .7, 1.4, 'rune'),
    'Beam': material('M_SkyCityBeaconFlow', (.21, .69, .62), .35, 1.4, 'beam'),
}
earth = load('/Game/ArtAsset/Scene/SkyIsland/Rock/Boulder/SM_SkyRock_A03_MO_Rock_Med_E')
crystal = load('/Game/ArtAsset/EchoesDemo/Meshes/SM_VFX_Gem_Plain_01_905154034c46')
systems = {
    'Wind': load('/Game/Combat/Wind/FX/NS_WindJet'),
    'Fire': load('/Game/Environment/NS_SceneCombustionSource'),
    'Thunder': load('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_ThunderParticles019'),
    'Water': load('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterParticle'),
}
rows = []
for name in ('Wind', 'Thunder', 'Water', 'Fire', 'Earth'):
    profile = load('/Game/Roguelike/Elements/DA_Resources_' + name)
    changed = missing_set(profile, 'energy_crystal_mesh', crystal)
    changed |= missing_set(profile, 'energy_crystal_material', load('/Game/ArtAsset/Scene/SkyCityMaterials/MI_SkyCity_Crystal'))
    if name == 'Earth':
        changed |= missing_set(profile, 'source_mesh', earth)
    else:
        changed |= missing_set(profile, 'source_niagara', systems[name])
        changed |= missing_set(profile, 'gather_niagara', systems[name])
    changed |= missing_set(profile, 'water_material', materials['WaterPatch'])
    if name == 'Wind':
        changed |= missing_set(profile, 'local_wind_motor_profile', load('/Game/Combat/Wind/Motors/DA_WindJet'))
    if changed:
        save(profile)
    rows.append(dict(element=name, resource_profile=profile.get_path_name(), changed=changed))

builds = {'Wind': 'GaleSword', 'Thunder': 'ConduitSword', 'Water': 'TideSword', 'Earth': 'StoneSword'}
for name, suffix in builds.items():
    definition = load('/Game/Roguelike/Saber/' + name + '/' + suffix + '/DA_' + suffix)
    styles = dict(definition.get_editor_property('presentations'))
    changed = False
    for role_name in ('CARRY', 'WEAPON', 'PROJECTILE', 'FIELD', 'LINK', 'IMPACT', 'MARK'):
        role = getattr(unreal.AscendSceneVisualRole, role_name)
        if role in styles:
            continue
        style = unreal.AscendSceneVisualStyle()
        style.set_editor_property('use_procedural_shape', name != 'Earth')
        if name == 'Earth':
            style.set_editor_property('mesh', earth)
        else:
            style.set_editor_property('material', materials[name])
            colors = {'Water': (.07, .38, .56), 'Wind': (.53, .79, .71), 'Thunder': (.66, .46, .91)}
            style.set_editor_property('tint', unreal.LinearColor(*colors[name], 1.))
        styles[role] = style
        changed = True
    if changed:
        definition.set_editor_property('presentations', styles)
        save(definition)

config = load('/Game/SkyCity/DA_SkyCity')
config_changed = False
for field, value in [('portal_platform_mesh', platform),
                     ('portal_beacon_mesh', load('/Game/ArtAsset/Scene/Props/SM_SkyCity_Obelisk')),
                     ('portal_rune_material', materials['Rune']), ('portal_beam_material', materials['Beam']),
                     ('portal_travel_sound', audio['Travel']), ('portal_ready_sound', audio['Ready'])]:
    config_changed |= missing_set(config, field, value)
if config_changed:
    save(config)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
report = dict(status='passed', version=VERSION, resources=rows, platform=platform.get_path_name(),
              materials={k: v.get_path_name() for k, v in materials.items()}, config=config.get_path_name(),
              gameplay_balance_preserved=True)
(ROOT / 'Saved/SkyCityResourcePresentationSetup.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SKYCITY_RESOURCE_PRESENTATION_INSTALLED ' + json.dumps(report, ensure_ascii=False))
