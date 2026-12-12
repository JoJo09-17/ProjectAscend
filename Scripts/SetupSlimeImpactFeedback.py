"""Add the existing enemy rim function to the Slime's authored material.

Run through RunEditorPython.py after compiling. The original PBR inputs and
emissive contribution are preserved. No shared enemy material/function is edited.
"""
import json
from pathlib import Path
import unreal

E = unreal.MaterialEditingLibrary
L = unreal.EditorAssetLibrary
profile = unreal.load_asset('/Game/Characters/Enemies/Configuration/DA_Slime')
instance = profile.get_editor_property('slime_material')
material = instance.get_editor_property('parent')
rim_function = unreal.load_asset('/Game/ArtAsset/Shaders/Material/Character/MF/MF_Rim')
hit_layer = unreal.load_asset('/Game/Materials/DA_HitReact_Enemy')
assert material and rim_function and hit_layer
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()

tag = 'Ascend.Slime.HitRim'
if L.get_metadata_tag(material, tag) not in ('v1', 'v2_fragment_mask'):
    properties = {
        'BaseColor': unreal.MaterialProperty.MP_BASE_COLOR,
        'Metallic': unreal.MaterialProperty.MP_METALLIC,
        'Specular': unreal.MaterialProperty.MP_SPECULAR,
        'Roughness': unreal.MaterialProperty.MP_ROUGHNESS,
        'Normal': unreal.MaterialProperty.MP_NORMAL,
        'EmissiveColor': unreal.MaterialProperty.MP_EMISSIVE_COLOR,
    }
    original = {name: (E.get_material_property_input_node(material, prop),
                        E.get_material_property_input_node_output_name(material, prop))
                for name, prop in properties.items()}
    with unreal.ScopedEditorTransaction('Add existing enemy hit rim to Slime'):
        material.modify()
        attributes = E.create_material_expression(material, unreal.MaterialExpressionMakeMaterialAttributes, 300, 500)
        rim = E.create_material_expression(material, unreal.MaterialExpressionMaterialFunctionCall, 600, 500)
        rim.set_material_function(rim_function)
        split = E.create_material_expression(material, unreal.MaterialExpressionBreakMaterialAttributes, 900, 500)
        attributes.set_editor_property('desc', 'Preserve authored Slime inputs for the shared enemy hit rim')
        rim.set_editor_property('desc', 'Shared enemy MF_Rim: driven by DA_HitReact_Enemy on a private MID')
        for name, (node, output) in original.items():
            if node:
                assert E.connect_material_expressions(node, output, attributes, name), name
        assert E.connect_material_expressions(attributes, '', rim, 'Input Attri')
        for name, value in [('RimIntensity', 0.), ('RimExponentIn', 3.)]:
            parameter = E.create_material_expression(material, unreal.MaterialExpressionScalarParameter, 300, 100)
            parameter.set_editor_property('parameter_name', name)
            parameter.set_editor_property('default_value', value)
            parameter.set_editor_property('group', 'Hit Reaction')
            assert E.connect_material_expressions(parameter, '', rim, name)
        color = E.create_material_expression(material, unreal.MaterialExpressionVectorParameter, 300, 300)
        color.set_editor_property('parameter_name', 'RimColor')
        color.set_editor_property('default_value', unreal.LinearColor(1, .35, .25, 1))
        color.set_editor_property('group', 'Hit Reaction')
        assert E.connect_material_expressions(color, '', rim, 'RimColor')
        assert E.connect_material_expressions(rim, '', split, 'Attr')
        assert E.connect_material_property(split, 'EmissiveColor', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        # Every non-emissive input still connects to its original expression.
        for name, prop in properties.items():
            if name != 'EmissiveColor':
                assert E.get_material_property_input_node(material, prop) == original[name][0], name
        L.set_metadata_tag(material, tag, 'v1')
        E.recompile_material(material)
        assert L.save_loaded_asset(material, only_if_is_dirty=False)

if L.get_metadata_tag(material, tag) != 'v2_fragment_mask':
    with unreal.ScopedEditorTransaction('Limit Slime hit rim to the struck connected body'):
        material.modify()
        # A failed editor script may leave its unconnected transient nodes behind.
        for expression in list(unreal.ObjectIterator(unreal.MaterialExpression)):
            if expression.get_outer() != material:
                continue
            point = (expression.get_editor_property('material_expression_editor_x'),
                     expression.get_editor_property('material_expression_editor_y'))
            if point in ((-200, 650), (-200, 800), (50, 650), (300, 650)):
                E.delete_material_expression(material, expression)
        split = E.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        rim = E.get_inputs_for_material_expression(material, split)[0]
        inputs = dict(zip([str(n) for n in E.get_material_expression_input_names(rim)],
                          E.get_inputs_for_material_expression(material, rim)))
        intensity = inputs['RimIntensity']
        uv = E.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -200, 650)
        uv.set_editor_property('coordinate_index', 0)
        token = E.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -200, 800)
        token.set_editor_property('parameter_name', 'SlimeHitFlashToken')
        token.set_editor_property('default_value', 0.)
        token.set_editor_property('use_custom_primitive_data', True)
        token.set_editor_property('primitive_data_index', 0)
        mask = E.create_material_expression(material, unreal.MaterialExpressionCustom, 50, 650)
        mask.set_editor_property('desc', 'Exact hit token encoded by MC connectivity; excludes detached unstruck bodies')
        mask.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        custom_inputs = []
        for name in ('UV', 'Token'):
            custom_input = unreal.CustomInput()
            custom_input.set_editor_property('input_name', name)
            custom_inputs.append(custom_input)
        mask.set_editor_property('inputs', custom_inputs)
        mask.set_editor_property('code', 'return Token > 0.0f && abs(UV.x - Token) < 0.25f ? 1.0f : 0.0f;')
        multiply = E.create_material_expression(material, unreal.MaterialExpressionMultiply, 300, 650)
        assert E.connect_material_expressions(uv, '', mask, 'UV')
        assert E.connect_material_expressions(token, '', mask, 'Token')
        assert E.connect_material_expressions(intensity, '', multiply, 'A')
        assert E.connect_material_expressions(mask, '', multiply, 'B')
        assert E.connect_material_expressions(multiply, '', rim, 'RimIntensity')
        L.set_metadata_tag(material, tag, 'v2_fragment_mask')
        E.recompile_material(material)
        assert L.save_loaded_asset(material, only_if_is_dirty=False)

assert {'RimIntensity', 'RimExponentIn'} <= {str(n) for n in E.get_scalar_parameter_names(material)}
assert 'RimColor' in {str(n) for n in E.get_vector_parameter_names(material)}
# Zero is the idle baseline, so an expired/cleared layer restores the original look.
E.set_material_instance_scalar_parameter_value(instance, 'RimIntensity', 0.)
assert L.save_loaded_asset(instance, only_if_is_dirty=False)
bound = hasattr(profile, 'hit_reaction_material')
if bound:
    if profile.get_editor_property('hit_reaction_material') is None:
        profile.set_editor_property('hit_reaction_material', hit_layer)
    assert L.save_loaded_asset(profile, only_if_is_dirty=False)
report = {'material': material.get_path_name(), 'function': rim_function.get_path_name(),
          'hit_layer': hit_layer.get_path_name(), 'profile_bound': bound,
          'particle_count': profile.get_editor_property('particle_count')}
Path(unreal.Paths.project_saved_dir(), 'SlimeImpactFeedbackSetup.json').write_text(json.dumps(report, indent=2))
unreal.log('SLIME_IMPACT_SETUP ' + json.dumps(report))
