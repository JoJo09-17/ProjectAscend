"""Run via RunEditorPython.py; add live wind color to foliage emissive output."""
import json
import shutil
from pathlib import Path
import unreal

E = unreal.MaterialEditingLibrary
L = unreal.EditorAssetLibrary
P = unreal.MaterialProperty
PATH = '/Game/ArtAsset/Environment/PainterlyGrass/Materials/Masters/M_Painterly_FoliageWind'
TAG = 'AscendWindBaseColorOverlay'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
material = L.load_asset(PATH)
assert material
editors = unreal.get_editor_subsystem(unreal.AssetEditorSubsystem)
assert L.save_loaded_asset(material, False)
editors.close_all_editors_for_asset(material)
base_node = E.get_material_property_input_node(material, P.MP_BASE_COLOR)
emissive_node = E.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR)
emissive_installed = (isinstance(emissive_node, unreal.MaterialExpressionCustom)
                      and 'Live wind speed' in str(emissive_node.get_editor_property('desc')))
effect_node = emissive_node if emissive_installed else base_node
parameter_names = {str(n) for n in E.get_scalar_parameter_names(material)}
installed = (isinstance(effect_node, unreal.MaterialExpressionCustom)
             and 'Live wind speed' in str(effect_node.get_editor_property('desc'))
             and {'WindColorOverlayStrength', 'WindColorFullWhiteSpeed'} <= parameter_names)
if installed:
    print('WIND_COLOR_OVERLAY_ALREADY_INSTALLED')
else:
    base = E.get_material_property_input_node(material, P.MP_BASE_COLOR)
    output = E.get_material_property_input_node_output_name(material, P.MP_BASE_COLOR)
    wpo = E.get_material_property_input_node(material, P.MP_WORLD_POSITION_OFFSET)
    names = [str(n) for n in E.get_material_expression_input_names(wpo)]
    sources = dict(zip(names, E.get_inputs_for_material_expression(material, wpo)))
    assert base and all(sources.get(n) for n in ('Position', 'WindTex', 'GridMin', 'GridSize', 'Bound'))
    preserved = {p: E.get_material_property_input_node(material, p) for p in
                 (P.MP_WORLD_POSITION_OFFSET, P.MP_OPACITY_MASK, P.MP_NORMAL, P.MP_SUBSURFACE_COLOR)}
    assert L.save_loaded_asset(material, False)
    root = Path(unreal.Paths.project_dir())
    backup = root / 'Backup/FoliageWindColor/M_Painterly_FoliageWind.uasset'
    backup.parent.mkdir(parents=True, exist_ok=True)
    if not backup.exists():
        shutil.copy2(root / ('Content/' + PATH.removeprefix('/Game/') + '.uasset'), backup)

    with unreal.ScopedEditorTransaction('Add foliage wind Base Color overlay'):
        material.modify()
        # A previous editor graph can overwrite the output while retaining metadata.
        # Remove only our disconnected expressions before reinstalling the branch.
        for old in list(unreal.ObjectIterator(unreal.MaterialExpression)):
            if old.get_outer() != material:
                continue
            ours = (isinstance(old, unreal.MaterialExpressionScalarParameter)
                    and str(old.get_editor_property('parameter_name')) in
                    ('WindColorOverlayStrength', 'WindColorFullWhiteSpeed'))
            ours = ours or (isinstance(old, unreal.MaterialExpressionCustom)
                            and 'Live wind speed' in str(old.get_editor_property('desc')))
            if ours:
                E.delete_material_expression(material, old)
        overlay = E.create_material_expression(material, unreal.MaterialExpressionCustom)
        overlay.set_editor_property('desc', 'Live wind speed as a white Base Color overlay')
        overlay.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        overlay.set_editor_property('code', '''
[branch] if (Strength <= 0.0 || Bound <= 0.0) return Color.rgb;
float3 uvw = (Position - GridMin) / max(GridSize, 1.0);
[branch] if (any(uvw < 0.0) || any(uvw > 1.0)) return Color.rgb;
float3 velocity = Texture3DSampleLevel(WindTex, WindTexSampler, uvw, 0).xyz;
float speedMask = saturate(length(velocity) / max(FullWhiteSpeed, 1.0));
return lerp(Color.rgb, float3(1, 1, 1), saturate(Strength) * saturate(Bound) * speedMask);
''')
        links = {n: (sources[n], 'RGB' if n in ('GridMin', 'GridSize') else '')
                 for n in ('Position', 'WindTex', 'GridMin', 'GridSize', 'Bound')}
        links['Color'] = (base, output)
        for pin, name, value, maximum, description in (
            ('Strength', 'WindColorOverlayStrength', 1.0, 1.0, 'White wind overlay opacity. Set to 0 to disable.'),
            ('FullWhiteSpeed', 'WindColorFullWhiteSpeed', 500.0, 2000.0, 'Wind speed in cm/s that maps to full white. Lower values show weaker wind.')):
            node = E.create_material_expression(material, unreal.MaterialExpressionScalarParameter)
            node.set_editor_property('parameter_name', name)
            node.set_editor_property('default_value', value)
            node.set_editor_property('slider_min', 0.0 if pin == 'Strength' else 1.0)
            node.set_editor_property('slider_max', maximum)
            node.set_editor_property('group', 'Wind Color Visualization')
            node.set_editor_property('desc', description)
            links[pin] = (node, '')
        inputs = []
        for name in links:
            item = unreal.CustomInput()
            item.set_editor_property('input_name', name)
            inputs.append(item)
        overlay.set_editor_property('inputs', inputs)
        for name, (node, pin) in links.items():
            assert E.connect_material_expressions(node, pin, overlay, name), name
        assert E.connect_material_property(overlay, '', P.MP_BASE_COLOR)
        for prop, source in preserved.items():
            assert E.get_material_property_input_node(material, prop) == source
        E.layout_material_expressions(material)
        E.recompile_material(material)
        L.set_metadata_tag(material, TAG, 'v1')
        assert L.save_loaded_asset(material, False)
    print('WIND_COLOR_OVERLAY_INSTALLED', material.get_path_name())

# Upgrade the existing overlay in place so authored strength settings are retained.
overlay = E.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR if emissive_installed else P.MP_BASE_COLOR)
assert isinstance(overlay, unreal.MaterialExpressionCustom)
if 'WindColor' not in {str(n) for n in E.get_vector_parameter_names(material)}:
    with unreal.ScopedEditorTransaction('Add foliage wind color parameter'):
        material.modify()
        overlay.modify()
        color = E.create_material_expression(material, unreal.MaterialExpressionVectorParameter)
        color.set_editor_property('parameter_name', 'WindColor')
        color.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
        color.set_editor_property('group', 'Wind Color Visualization')
        color.set_editor_property('desc', 'Wind overlay RGB color; opacity is controlled by WindColorOverlayStrength.')
        inputs = list(overlay.get_editor_property('inputs'))
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', 'OverlayColor')
        inputs.append(pin)
        overlay.set_editor_property('inputs', inputs)
        code = overlay.get_editor_property('code')
        assert 'float3(1, 1, 1)' in code
        overlay.set_editor_property('code', code.replace('float3(1, 1, 1)', 'OverlayColor.rgb'))
        overlay.set_editor_property('desc', 'Live wind speed as a configurable Base Color overlay')
        assert E.connect_material_expressions(color, 'RGB', overlay, 'OverlayColor')
        E.layout_material_expressions(material)
        E.recompile_material(material)
        L.set_metadata_tag(material, TAG, 'v2')
        assert L.save_loaded_asset(material, False)
assert 'WindColor' in {str(n) for n in E.get_vector_parameter_names(material)}

if not emissive_installed:
    sources = dict(zip([str(n) for n in E.get_material_expression_input_names(overlay)],
                       E.get_inputs_for_material_expression(material, overlay)))
    original_base = sources['Color']
    original_output = E.get_input_node_output_name_for_material_expression(overlay, original_base)
    assert original_output is not None
    original_emissive = E.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR)
    emissive_output = E.get_material_property_input_node_output_name(material, P.MP_EMISSIVE_COLOR)
    preserved = {p: E.get_material_property_input_node(material, p) for p in
                 (P.MP_WORLD_POSITION_OFFSET, P.MP_OPACITY_MASK, P.MP_NORMAL, P.MP_SUBSURFACE_COLOR)}
    with unreal.ScopedEditorTransaction('Move wind color from Base Color to Emissive'):
        material.modify()
        overlay.modify()
        assert E.connect_material_property(original_base, original_output, P.MP_BASE_COLOR)
        if original_emissive is None:
            original_emissive = E.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
            original_emissive.set_editor_property('constant', unreal.LinearColor(0, 0, 0, 1))
            emissive_output = ''
        assert E.connect_material_expressions(original_emissive, emissive_output, overlay, 'Color')
        code = overlay.get_editor_property('code')
        old_return = 'return lerp(Color.rgb, OverlayColor.rgb, saturate(Strength) * saturate(Bound) * speedMask);'
        assert old_return in code
        overlay.set_editor_property('code', code.replace(old_return,
            'return Color.rgb + OverlayColor.rgb * max(Strength, 0.0) * saturate(Bound) * speedMask;'))
        overlay.set_editor_property('desc', 'Live wind speed added to original Emissive Color')
        assert E.connect_material_property(overlay, '', P.MP_EMISSIVE_COLOR)
        strength = sources['Strength']
        strength.set_editor_property('slider_max', 10.0)
        strength.set_editor_property('desc', 'Wind emissive intensity. 0 disables wind emission; values above 1 brighten it.')
        sources['OverlayColor'].set_editor_property('desc', 'Wind emissive RGB color; intensity uses WindColorOverlayStrength.')
        for prop, source in preserved.items():
            assert E.get_material_property_input_node(material, prop) == source
        E.layout_material_expressions(material)
        E.recompile_material(material)
        L.set_metadata_tag(material, TAG, 'v3_emissive')
        assert L.save_loaded_asset(material, False)
        assert E.get_material_property_input_node(material, P.MP_BASE_COLOR) == original_base
        assert E.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR) == overlay
    print('WIND_COLOR_MOVED_TO_EMISSIVE')

report = {'material': PATH, 'instances': [], 'saved_instances': []}
reopen = []
required = {'WindColorOverlayStrength', 'WindColorFullWhiteSpeed'}
assert required <= {str(n) for n in E.get_scalar_parameter_names(material)}
for path in L.list_assets('/Game/ArtAsset/Environment/PainterlyGrass/Materials', recursive=True, include_folder=False):
    instance = L.load_asset(path)
    if not isinstance(instance, unreal.MaterialInstanceConstant):
        continue
    if instance.get_editor_property('parent') != material:
        continue
    E.update_material_instance(instance)
    assert required <= {str(n) for n in E.get_scalar_parameter_names(instance)}, path
    assert 'WindColor' in {str(n) for n in E.get_vector_parameter_names(instance)}, path
    assert L.save_loaded_asset(instance, False)
    if editors.close_all_editors_for_asset(instance):
        reopen.append(instance)
    report['saved_instances'].append(path)
assert report['saved_instances'], 'No authored foliage instances verified'
if reopen:
    editors.open_editor_for_assets(reopen)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    for component in actor.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent):
        for slot in range(component.get_num_materials()):
            instance = component.get_material(slot)
            if not isinstance(instance, unreal.MaterialInstanceDynamic):
                continue
            if 'WindColorOverlayStrength' not in [str(n) for n in E.get_scalar_parameter_names(instance)]:
                continue
            assert instance.get_scalar_parameter_value('WindFieldBound') == 1.0
            assert instance.get_texture_parameter_value('WindVolume')
            report['instances'].append({'material': instance.get_name(),
                'strength': instance.get_scalar_parameter_value('WindColorOverlayStrength'),
                'full_white_speed': instance.get_scalar_parameter_value('WindColorFullWhiteSpeed')})
out = Path(unreal.Paths.project_saved_dir()) / 'FoliageWindColorVerification.json'
out.write_text(json.dumps(report, indent=2), encoding='utf-8')
print('WIND_COLOR_VERIFIED', json.dumps(report))
