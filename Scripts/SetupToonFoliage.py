"""Create a missing foliage example; never replace user materials or profiles."""
import unreal

ROOT = "/Game/Materials/Toon"
edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
path = ROOT + "/M_ToonFoliage"
assert unreal.SystemLibrary.get_console_variable_int_value("r.Substrate") == 0
if not unreal.EditorAssetLibrary.does_asset_exist(path):
    material = tools.create_asset("M_ToonFoliage", ROOT, unreal.Material, unreal.MaterialFactoryNew())
    assert material
    material.set_editor_property("two_sided", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    for index, (name, value, prop) in enumerate((
        ("BaseColor", (.08, .22, .025), unreal.MaterialProperty.MP_BASE_COLOR),
        ("SubsurfaceColor", (.12, .35, .035), unreal.MaterialProperty.MP_SUBSURFACE_COLOR),
        ("Roughness", .8, unreal.MaterialProperty.MP_ROUGHNESS),
        ("Specular", .5, unreal.MaterialProperty.MP_SPECULAR),
        ("Opacity", .5, unreal.MaterialProperty.MP_OPACITY),
        ("OpacityMask", 1., unreal.MaterialProperty.MP_OPACITY_MASK),
    )):
        vector = isinstance(value, tuple)
        node = edit.create_material_expression(material,
            unreal.MaterialExpressionVectorParameter if vector else unreal.MaterialExpressionScalarParameter,
            -500, index * 140)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", unreal.LinearColor(*value, 1.) if vector else value)
        assert edit.connect_material_property(node, "", prop), name
    edit.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    unreal.log("TOON_FOLIAGE_MATERIAL_CREATED " + material.get_path_name())
else:
    material = unreal.load_asset(path)
    unreal.log("TOON_FOLIAGE_EXISTING_MATERIAL_PRESERVED " + material.get_path_name())

instance_path = ROOT + "/MI_ToonFoliage"
if not unreal.EditorAssetLibrary.does_asset_exist(instance_path):
    instance = tools.create_asset("MI_ToonFoliage", ROOT, unreal.MaterialInstanceConstant,
                                  unreal.MaterialInstanceConstantFactoryNew())
    assert instance
    edit.set_material_instance_parent(instance, material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(instance)
unreal.log("TOON_FOLIAGE_ASSETS_READY shared_profile=1; no_profile_edits")
