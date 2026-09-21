"""Read-only check of the energy orb material and Niagara system assets.

    python Scripts/RunEditorPython.py Scripts/InspectNiagaraSystemAsset.py
"""
import unreal

SYSTEM = '/Game/Combat/Energy/NS_EnergyOrb'
SPRITE_MATERIAL = '/Game/Combat/Energy/M_EnergyOrbSprite'
BASE_MATERIAL = '/Game/Combat/Energy/M_EnergyOrb'


def log(text):
    unreal.log('[OrbInspect] {}'.format(text))


def inspect_material(path):
    editing = unreal.MaterialEditingLibrary
    material = unreal.load_asset(path)
    if not material:
        log('{} is MISSING'.format(path))
        return
    usages = []
    for name in ('MATUSAGE_NiagaraSprites', 'MATUSAGE_ParticleSprites', 'MATUSAGE_MeshParticles'):
        usage = getattr(unreal.MaterialUsage, name, None)
        if usage is None:
            continue
        try:
            if editing.has_material_usage(material, usage):
                usages.append(name)
        except Exception as exc:
            log('    usage {} query failed: {}'.format(name, exc))
    log('{} blend={} shading={} usages=[{}]'.format(
        path,
        material.get_editor_property('blend_mode'),
        material.get_editor_property('shading_model'),
        ','.join(usages)))
    log('    num_expressions={}'.format(editing.get_num_material_expressions(material)))
    for prop in ('MP_EMISSIVE_COLOR', 'MP_OPACITY'):
        enum_value = getattr(unreal.MaterialProperty, prop)
        node = editing.get_material_property_input_node(material, enum_value)
        log('    {} <- {}'.format(prop, node.get_class().get_name() if node else 'None'))


def inspect_system(path):
    system = unreal.load_asset(path)
    if not system:
        log('{} is MISSING'.format(path))
        return
    log('{} class={}'.format(path, system.get_class().get_name()))
    log('    emitter_count={}'.format(
        unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)))
    log('    has_User.OrbMaterial={}'.format(
        unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, 'User.OrbMaterial')))
    try:
        parameters = unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(system)
        log('    user_parameters={}'.format(list(parameters)))
    except Exception as exc:
        log('    user parameter query failed: {}'.format(exc))


inspect_material(BASE_MATERIAL)
inspect_material(SPRITE_MATERIAL)
inspect_system(SYSTEM)
log('ORB_INSPECT_DONE')
