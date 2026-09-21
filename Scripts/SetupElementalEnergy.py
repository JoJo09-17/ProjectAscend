"""Create the elemental energy assets and wire them into the player and enemy blueprints.

Run once (idempotent): builds /Game/Combat/Energy, the self-lit orb material, the DA_EnergyDrop
profile, and turns on drop/absorb on the blueprint templates.
"""
import unreal

FOLDER = '/Game/Combat/Energy'
PROFILE_PATH = FOLDER + '/DA_EnergyDrop'
MATERIAL_PATH = FOLDER + '/M_EnergyOrb'
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {}


def ensure_material():
    material = unreal.load_asset(MATERIAL_PATH)
    if material:
        return material
    material = tools.create_asset('M_EnergyOrb', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    # Emissive = Color * Glow, both exposed so the profile can retint every orb at runtime.
    color = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionVectorParameter, -520, 0)
    color.set_editor_property('parameter_name', 'Color')
    color.set_editor_property('default_value', unreal.LinearColor(0.15, 0.65, 1.0, 1.0))
    glow = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionScalarParameter, -520, 220)
    glow.set_editor_property('parameter_name', 'Glow')
    glow.set_editor_property('default_value', 2.5)
    multiply = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionMultiply, -260, 90)
    unreal.MaterialEditingLibrary.connect_material_expressions(color, '', multiply, 'A')
    unreal.MaterialEditingLibrary.connect_material_expressions(glow, '', multiply, 'B')
    unreal.MaterialEditingLibrary.connect_material_property(multiply, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material


def ensure_profile(material):
    profile = unreal.load_asset(PROFILE_PATH)
    if not profile:
        profile = tools.create_asset('DA_EnergyDrop', FOLDER, unreal.AscendEnergyProfile, unreal.DataAssetFactory())
    profile.set_editor_property('orbs_per_kill', 1)
    profile.set_editor_property('energy_per_orb', 10.0)
    profile.set_editor_property('drop_scatter_radius', 70.0)
    profile.set_editor_property('orb_lifetime', 0.0)
    profile.set_editor_property('orb_radius', 18.0)
    profile.set_editor_property('orb_color', unreal.LinearColor(0.15, 0.65, 1.0, 1.0))
    profile.set_editor_property('orb_material', material)
    profile.set_editor_property('absorb_radius', 800.0)
    profile.set_editor_property('absorb_pull_speed', 1600.0)
    profile.set_editor_property('absorb_arrive_distance', 70.0)
    profile.set_editor_property('absorb_anchor_offset', unreal.Vector(0.0, 0.0, 40.0))
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)
    return profile


def configure_blueprint(path, drops, absorbs, profile):
    blueprint = unreal.load_asset(path)
    if not blueprint:
        report[path] = 'missing'
        return
    cdo = unreal.get_default_object(blueprint.generated_class())
    energy = cdo.get_component_by_class(unreal.AscendEnergyComponent)
    if not energy:
        report[path] = 'no energy component'
        return
    blueprint.modify()
    energy.set_editor_property('energy_profile', profile)
    energy.set_editor_property('drops_energy_on_death', drops)
    energy.set_editor_property('can_absorb_energy', absorbs)
    report[path] = 'drops={} absorbs={}'.format(
        energy.get_editor_property('drops_energy_on_death'),
        energy.get_editor_property('can_absorb_energy'))
    assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False)


def zero_player_mana(ability_set_path):
    """The energy gauge starts empty: the ability set initializes Mana at spawn, not the CDO.

    The initializer array is rebuilt instead of edited in place, because the structs handed out by
    get_editor_property are copies, so writing to one of those would be silently dropped.
    """
    ability_set = unreal.load_asset(ability_set_path)
    assert ability_set, ability_set_path
    rebuilt = []
    for entry in ability_set.get_editor_property('granted_attribute_initializers'):
        copy = unreal.AscendAbilitySet_AttributeInitializer()
        copy.set_editor_property('attribute_tag', entry.get_editor_property('attribute_tag'))
        is_mana = entry.get_editor_property('attribute_tag').get_editor_property('tag_name') == 'Attribute.Mana'
        copy.set_editor_property('base_value', 0.0 if is_mana else entry.get_editor_property('base_value'))
        # Optional current-value override: not used by this set, so a name mismatch is not fatal.
        for field in ('b_override_current_value', 'override_current_value'):
            try:
                copy.set_editor_property(field, entry.get_editor_property(field))
                copy.set_editor_property('current_value', entry.get_editor_property('current_value'))
                break
            except Exception:
                continue
        rebuilt.append(copy)
    ability_set.modify()
    ability_set.set_editor_property('granted_attribute_initializers', rebuilt)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(ability_set, only_if_is_dirty=False)
    mana_values = [entry.get_editor_property('base_value') for entry in
                   ability_set.get_editor_property('granted_attribute_initializers')
                   if entry.get_editor_property('attribute_tag').get_editor_property('tag_name') == 'Attribute.Mana']
    assert saved, 'failed to save ' + ability_set_path
    assert mana_values == [0.0], mana_values
    report[ability_set_path] = 'mana_initializer={}'.format(mana_values[0])


material = ensure_material()
profile = ensure_profile(material)
report['material'] = material.get_path_name()
report['profile'] = profile.get_path_name()
zero_player_mana('/Game/Blueprints/AbilitySystem/AbilitySets/AbilitySet_Player')

# Enemies drop, the player absorbs. Children inherit the template unless they override it.
for path in ('/Game/Blueprints/BP_AscendEnemy', '/Game/Blueprints/AI/BP_Archer', '/Game/Blueprints/AI/BP_Saber'):
    configure_blueprint(path, True, False, profile)
for path in ('/Game/Blueprints/BP_AscendPlayerCharacter', '/Game/Blueprints/BP_AscendFighter'):
    configure_blueprint(path, False, True, profile)

for key, value in report.items():
    print('{}={}'.format(key, value))
unreal.log('ELEMENTAL_ENERGY_SETUP_DONE')
