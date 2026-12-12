"""Build material variants from imported textures and assign the Blender slots."""
import json
from pathlib import Path
import traceback
import unreal

dest = '/Game/Characters/Yasuo'
folder = dest + '/Materials'
saved = Path(unreal.Paths.project_saved_dir()) / 'YasuoMaterialsReport.json'
report = {'materials': {}, 'slots': [], 'status': 'started'}
assets = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
editing = unreal.MaterialEditingLibrary

def load_texture(name):
    texture = unreal.load_asset(dest + '/Textures/' + name)
    assert isinstance(texture, unreal.Texture2D), name
    return texture

try:
    base = unreal.load_asset(folder + '/M_Yasuo_Unlit')
    if not base:
        base = assets.create_asset('M_Yasuo_Unlit', folder, unreal.Material, unreal.MaterialFactoryNew())
        base.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        base.set_editor_property('two_sided', True)
        sample = editing.create_material_expression(base, unreal.MaterialExpressionTextureSampleParameter2D, -300, 0)
        sample.set_editor_property('parameter_name', 'ColorTexture')
        sample.set_editor_property('texture', load_texture('T_Yasuo__0'))
        assert editing.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        editing.recompile_material(base)
        assert library.save_loaded_asset(base, only_if_is_dirty=False)

    variants = {
        'Main': 'T_Yasuo__0',
        'Human': 'T_Yasuo_skin09_human_cm_tx',
        'Demon': 'T_Yasuo_skin09_demon_cm_tx',
        'Death': 'T_Yasuo_skin09_death_cm_tx',
        'Q': 'T_Yasuo_skin09_q_cm_tx',
    }
    instances = {}
    for label, texture_name in variants.items():
        name = 'MI_Yasuo_' + label
        instance = unreal.load_asset(folder + '/' + name)
        if not instance:
            instance = assets.create_asset(name, folder, unreal.MaterialInstanceConstant,
                                           unreal.MaterialInstanceConstantFactoryNew())
        instance.set_editor_property('parent', base)
        editing.set_material_instance_texture_parameter_value(instance, 'ColorTexture', load_texture(texture_name))
        assert editing.get_material_instance_texture_parameter_value(instance, 'ColorTexture') == load_texture(texture_name)
        assert library.save_loaded_asset(instance, only_if_is_dirty=False)
        instances[label] = instance
        report['materials'][label] = instance.get_path_name()

    mesh = unreal.load_asset(dest + '/Mesh/SK_Yasuo')
    assert isinstance(mesh, unreal.SkeletalMesh)
    slots = mesh.get_editor_property('materials')
    assigned = []
    for slot in slots:
        name = str(slot.get_editor_property('material_slot_name'))
        label = 'Main'
        assigned.append(unreal.SkeletalMaterial(
            material_interface=instances[label],
            material_slot_name=slot.get_editor_property('material_slot_name')))
        report['slots'].append({'name': name, 'material': label})
    mesh.set_editor_property('materials', assigned)
    assert all(slot.get_editor_property('material_interface').get_path_name().startswith(folder + '/')
               for slot in mesh.get_editor_property('materials')), 'Material assignment did not stick'
    assert library.save_loaded_asset(mesh, only_if_is_dirty=False)
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['traceback'] = traceback.format_exc()
    unreal.log_error(report['traceback'])
finally:
    saved.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('YASUO_MATERIAL_REPORT=' + str(saved))
