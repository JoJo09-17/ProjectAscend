"""Switch the elemental energy pickup from a self-lit sphere to a Niagara effect.

Run after compiling ProjectAscend (the builder lives in UAscendEnergyEditorLibrary):

    python Scripts/RunEditorPython.py Scripts/SetupElementalEnergyOrb.py

Idempotent: the sprite material is rebuilt from M_EnergyOrb each run and the Niagara system is
recreated, so a rerun never stacks emitters. The sphere material M_EnergyOrb is left alone, which
keeps the sphere as a working fallback when the profile's OrbNiagaraSystem is cleared.
"""
import unreal

FOLDER = '/Game/Combat/Energy'
BASE_MATERIAL = FOLDER + '/M_EnergyOrb'
SPRITE_MATERIAL = FOLDER + '/M_EnergyOrbSprite'
SYSTEM = FOLDER + '/NS_EnergyOrb'
PROFILE_PATH = FOLDER + '/DA_EnergyDrop'

report = {}
warnings = []


def log(text):
    unreal.log('[EnergyOrbSetup] {}'.format(text))


def try_set(target, prop, value, label):
    """set_editor_property with a name that may differ between engine versions."""
    try:
        target.set_editor_property(prop, value)
        return True
    except Exception as exc:
        warnings.append('{}: {} ({})'.format(label, prop, exc))
        return False


def ensure_sprite_material():
    """Rebuild the sprite material as a tinted, soft-edged additive sprite.

    Derived from M_EnergyOrb on purpose: it inherits the Color/Glow parameters the orb actor drives
    through one dynamic material instance, and it must never be edited into the sphere material
    because M_EnergyOrb is still the fallback look.
    """
    library = unreal.EditorAssetLibrary
    # Clear the profile's reference to the old sprite material before replacing it, for the same
    # reason the system is cleared below: a referenced asset cannot be deleted.
    stale_profile = unreal.load_asset(PROFILE_PATH)
    if stale_profile:
        stale_profile.set_editor_property('orb_material', None)
    tag_source_material_for_sprites()
    if library.does_asset_exist(SPRITE_MATERIAL):
        assert library.delete_asset(SPRITE_MATERIAL), 'could not delete the previous ' + SPRITE_MATERIAL
    material = library.duplicate_asset(BASE_MATERIAL, SPRITE_MATERIAL)
    assert material, 'could not derive {} from {}'.format(SPRITE_MATERIAL, BASE_MATERIAL)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)

    editing = unreal.MaterialEditingLibrary
    # The Color/Glow parameters are inherited from M_EnergyOrb: the sphere and the effect are meant
    # to share one tint, so their absence here would mean the orb actor's MID silently does nothing.
    inherited = {
        'Color': editing.get_material_default_vector_parameter_value(material, 'Color'),
        'Glow': editing.get_material_default_scalar_parameter_value(material, 'Glow'),
    }
    report['sprite_material_parameters'] = 'Color={} Glow={}'.format(inherited['Color'], inherited['Glow'])

    # Soft radial edge: a sprite standing in for a plasma ball must not draw as a hard square.
    # Built from arithmetic rather than the SphereMask node, whose radius default (256) would erase
    # every particle in UV space and whose properties are protected from script.
    uv = editing.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, 320)
    center = editing.create_material_expression(material, unreal.MaterialExpressionConstant2Vector, -900, 460)
    try_set(center, 'r', 0.5, 'uv centre r')
    try_set(center, 'g', 0.5, 'uv centre g')
    offset = editing.create_material_expression(material, unreal.MaterialExpressionSubtract, -700, 360)
    editing.connect_material_expressions(uv, '', offset, 'A')
    editing.connect_material_expressions(center, '', offset, 'B')
    distance = editing.create_material_expression(material, unreal.MaterialExpressionLength, -540, 360)
    editing.connect_material_expressions(offset, '', distance, '')

    # falloff = saturate(1 - radius)^2: bright core, soft rim, nothing at the quad corners.
    one_minus = editing.create_material_expression(material, unreal.MaterialExpressionOneMinus, -380, 360)
    editing.connect_material_expressions(distance, '', one_minus, '')
    clamped = editing.create_material_expression(material, unreal.MaterialExpressionClamp, -220, 360)
    try_set(clamped, 'min_default', 0.0, 'falloff clamp min')
    try_set(clamped, 'max_default', 1.0, 'falloff clamp max')
    editing.connect_material_expressions(one_minus, '', clamped, '')
    falloff = editing.create_material_expression(material, unreal.MaterialExpressionMultiply, -60, 360)
    editing.connect_material_expressions(clamped, '', falloff, 'A')
    editing.connect_material_expressions(clamped, '', falloff, 'B')

    # Emissive = Color * Glow * falloff. Re-linking the emissive input replaces the sphere's
    # Color * Glow chain, so both parameters are wired explicitly here instead of inherited.
    glow = editing.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, 180)
    try_set(glow, 'parameter_name', 'Glow', 'glow parameter')
    # Matches the profile's OrbGlow: the orb actor drives both through one dynamic instance, but the
    # asset default has to look right on its own too (thumbnails, a hand-placed effect).
    try_set(glow, 'default_value', 6.0, 'glow default')
    color = editing.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, 0)
    try_set(color, 'parameter_name', 'Color', 'color parameter')
    try_set(color, 'default_value', unreal.LinearColor(0.15, 0.65, 1.0, 1.0), 'color default')

    tint = editing.create_material_expression(material, unreal.MaterialExpressionMultiply, -700, 90)
    editing.connect_material_expressions(color, '', tint, 'A')
    editing.connect_material_expressions(glow, '', tint, 'B')
    shaped = editing.create_material_expression(material, unreal.MaterialExpressionMultiply, 120, 200)
    editing.connect_material_expressions(tint, '', shaped, 'A')
    editing.connect_material_expressions(falloff, '', shaped, 'B')
    editing.connect_material_property(shaped, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Additive blending ignores opacity for coverage, but leaving it at the material default keeps the
    # sprite from drawing as a black square if the blend mode is ever switched to translucent.
    editing.connect_material_property(falloff, '', unreal.MaterialProperty.MP_OPACITY)

    editing.layout_material_expressions(material)
    editing.recompile_material(material)
    # Niagara refuses to draw a sprite material without this usage flag.
    unreal.AscendEnergyEditorLibrary.ensure_niagara_sprite_usage(material)
    editing.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False), \
        'failed to save ' + SPRITE_MATERIAL
    return material


def tag_source_material_for_sprites():
    """Flag the sphere material as usable by Niagara sprites.

    The sprite material is duplicated from it, and the duplicate carries the flag over: a sprite
    material without it renders as nothing, which is a silent failure at runtime.
    """
    base = unreal.load_asset(BASE_MATERIAL)
    assert base, BASE_MATERIAL
    unreal.AscendEnergyEditorLibrary.ensure_niagara_sprite_usage(base)
    unreal.MaterialEditingLibrary.recompile_material(base)
    assert unreal.EditorAssetLibrary.save_loaded_asset(base, only_if_is_dirty=False), \
        'failed to save ' + BASE_MATERIAL


def clear_phantom_package():
    """Remove an interrupted save's leftover: a registered package with no file and no asset.

    A crash between "package created" and "package written" leaves a Package object in the registry.
    `does_asset_exist` then says true, deleting it fails because there is nothing to delete, and
    creating a new asset at the path is refused as a duplicate. Renaming the empty package frees the
    path. Without this the system asset can never be rebuilt in that session again.
    """
    if not unreal.EditorAssetLibrary.does_asset_exist(SYSTEM):
        return
    if unreal.load_asset(SYSTEM):
        return
    package = unreal.find_package(SYSTEM)
    if not package:
        return
    package.rename('/Temp/PhantomNS_EnergyOrb')
    unreal.EditorAssetLibrary.delete_asset(SYSTEM)
    warnings.append('cleared a phantom package at {}'.format(SYSTEM))


def build_system(material):
    library = unreal.EditorAssetLibrary
    # Drop the profile's references first: deleting an asset that a saved data asset still points at
    # fails outright, and the profile is rewritten at the end of this script anyway.
    stale_profile = unreal.load_asset(PROFILE_PATH)
    if stale_profile:
        stale_profile.set_editor_property('orb_niagara_system', None)
        stale_profile.set_editor_property('orb_material', None)
    clear_phantom_package()
    # The builder refuses to create over an existing asset (that would silently stack a second set of
    # emitters), so the old one goes first. Deleting through the asset library is what clears the
    # registry entry; removing the object alone leaves the path taken and creation then fails.
    if library.does_asset_exist(SYSTEM):
        assert library.delete_asset(SYSTEM), 'could not delete the previous ' + SYSTEM
        assert not library.does_asset_exist(SYSTEM), SYSTEM + ' survived deletion'
    system = unreal.AscendEnergyEditorLibrary.build_energy_orb_system(FOLDER, 'NS_EnergyOrb', material)
    assert system, 'the Niagara orb system was not created'
    assert unreal.EditorAssetLibrary.save_loaded_asset(system, only_if_is_dirty=False), \
        'failed to save ' + SYSTEM
    return system


def wire_profile(system, sprite_material):
    profile = unreal.load_asset(PROFILE_PATH)
    assert profile, PROFILE_PATH
    profile.modify()
    profile.set_editor_property('orb_niagara_system', system)
    profile.set_editor_property('orb_material', sprite_material)
    profile.set_editor_property('orb_glow', 6.0)
    profile.set_editor_property('absorb_effect_duration', 0.35)
    # The effect is authored around a ~40 cm ball, so the profile radius stays where it was.
    profile.set_editor_property('orb_radius', 18.0)
    profile.set_editor_property('orb_color', unreal.LinearColor(0.15, 0.65, 1.0, 1.0))
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False), \
        'failed to save ' + PROFILE_PATH
    report['profile_system'] = profile.get_editor_property('orb_niagara_system').get_path_name()
    report['profile_material'] = profile.get_editor_property('orb_material').get_path_name()
    report['orb_radius'] = profile.get_editor_property('orb_radius')
    report['orb_glow'] = profile.get_editor_property('orb_glow')


def assert_system_shape(system):
    """A rebuilt system must carry exactly the two orb emitters, never a stacked extra pair."""
    count = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
    report['system_emitters'] = count
    assert count == 2, 'expected 2 emitters (core + motes), found {}'.format(count)
    assert unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, 'User.OrbMaterial'), \
        'the effect lost its User.OrbMaterial parameter'


sprite = ensure_sprite_material()
orb_system = build_system(sprite)
assert_system_shape(orb_system)
wire_profile(orb_system, sprite)
report['sprite_material'] = sprite.get_path_name()
report['system'] = orb_system.get_path_name()

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
for warning in warnings:
    print('WARNING {}'.format(warning))
    unreal.log_warning('[EnergyOrbSetup] {}'.format(warning))
unreal.log('ENERGY_ORB_SETUP_DONE')
