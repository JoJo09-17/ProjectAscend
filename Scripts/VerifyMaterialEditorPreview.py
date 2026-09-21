"""Verify the MaterialController editor preview flow against a real level actor.

Run through RunEditorPython.py while the project editor is open, then run
VerifyMaterialPreviewCurveLive.py as a second command so the editor has ticked real frames
between the two.

Covers the three-step interaction: Preview arms the snap, clicking a model binds it and
replaces its material slots with private MIDs, and Add Effect starts the DA on it with each
parameter's own UseCurve switch driving its own curve.
"""
import unreal

subsystem = unreal.get_editor_subsystem(unreal.AscendMaterialPreviewSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert subsystem and actors, 'Material preview subsystem is unavailable'

CONTROLLER_PATH = '/Game/Materials/DA_MaterialControllerPreview'


def mesh_of(actor):
    candidates = [component for component in actor.get_components_by_class(unreal.MeshComponent)
                  if component.get_num_materials() > 0]
    for component in candidates:
        if isinstance(component, unreal.SkeletalMeshComponent):
            return component
    return candidates[0] if candidates else None


def materials_of(component):
    return [component.get_material(index) for index in range(component.get_num_materials())]


def parent_of(material):
    return material.get_editor_property('parent') if isinstance(material, unreal.MaterialInstanceDynamic) else material


def preview_material():
    """The MID the subsystem is showing right now, never a cached handle."""
    target = subsystem.get_preview_target()
    assert target, 'nothing is bound to the preview'
    return target.get_material(0), target


def rim_of(controller):
    return controller.get_editor_property('rim')


def set_rim(controller, rim):
    controller.set_editor_property('rim', rim)


def set_scalar_parameter(rim, property_name, value=None, use_curve=None, curve_text=None):
    """Copy-edit-write one scalar parameter entry, the way the Details panel does it."""
    entry = rim.get_editor_property(property_name)
    if value is not None:
        entry.set_editor_property('value', value)
    if use_curve is not None:
        entry.set_editor_property('use_curve', use_curve)
    if curve_text is not None:
        curve = entry.get_editor_property('life_curve')
        assert curve.import_text(curve_text), f'could not author {property_name} curve'
        entry.set_editor_property('life_curve', curve)
    rim.set_editor_property(property_name, entry)
    return entry


def set_vector_parameter(rim, property_name, value=None, use_curve=None, curve_text=None):
    entry = rim.get_editor_property(property_name)
    if value is not None:
        entry.set_editor_property('value', value)
    if use_curve is not None:
        entry.set_editor_property('use_curve', use_curve)
    if curve_text is not None:
        curve = entry.get_editor_property('life_curve')
        assert curve.import_text(curve_text), f'could not author {property_name} curve'
        entry.set_editor_property('life_curve', curve)
    rim.set_editor_property(property_name, entry)
    return entry


EMPTY_CURVE = '(EditorCurveData=(Keys=),ExternalCurve=None)'


def curve_with_keys(start, end, span_seconds):
    """Curve keys are in seconds since the layer started, so they span 0..Duration."""
    return ('(EditorCurveData=(Keys='
            f'((Time=0.000000,Value={start:.6f},InterpMode=RCIM_Linear),'
            f'(Time={span_seconds:.6f},Value={end:.6f},InterpMode=RCIM_Linear)))'
            ',ExternalCurve=None)')


# 1. Author the asset: rim on, distinct constants, and the curves are all off at first.
if unreal.EditorAssetLibrary.does_asset_exist(CONTROLLER_PATH):
    controller = unreal.load_asset(CONTROLLER_PATH)
else:
    controller = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'DA_MaterialControllerPreview', '/Game/Materials', unreal.AscendMaterialController, unreal.DataAssetFactory())
controller.set_editor_property('duration', 0.2)
controller.set_editor_property('scalar_parameters', {})
controller.set_editor_property('vector_parameters', {})

rim = rim_of(controller)
rim.set_editor_property('enabled', True)
set_vector_parameter(rim, 'rim_color', value=unreal.LinearColor(.8, .4, .2, 1), use_curve=False, curve_text=EMPTY_CURVE)
set_scalar_parameter(rim, 'rim_exponent_in', value=2.0, use_curve=False, curve_text=EMPTY_CURVE)
set_scalar_parameter(rim, 'rim_intensity', value=6.0, use_curve=False, curve_text=EMPTY_CURVE)
set_rim(controller, rim)
unreal.EditorAssetLibrary.save_loaded_asset(controller)

# 2. Select a level model, then arm the preview through Preview. The click only binds and
# overlays; nothing is animated until Add Effect is pressed.
target_actor = None
for actor in actors.get_all_level_actors():
    if mesh_of(actor):
        target_actor = actor
        break
assert target_actor, 'No level actor with materials was found in the map'
subsystem.clear_preview()
subsystem.set_preview_asset(None)
actors.set_selected_level_actors([])

# Ascend characters own a MaterialController already; the probe must only check that the
# preview never adds another one to the snapped actor.
authored_component_count = len(list(target_actor.get_components_by_class(unreal.AscendMaterialControllerComponent)))
authored = [parent_of(material) for material in materials_of(mesh_of(target_actor))]
assert all(material is not None for material in authored), f'unresolved authored material in {authored}'
print('AUTHORED', [material.get_name() for material in authored])

# Arming alone must not touch the level.
subsystem.set_preview_asset(controller)
assert subsystem.is_waiting_for_selection(), 'Preview did not arm the snap'
assert subsystem.get_preview_target() is None, 'arming must not bind anything yet'
assert [parent_of(material) for material in materials_of(mesh_of(target_actor))] == authored, \
    'arming changed level materials'
print('SNAP ARMED')

# The viewport click binds the model and overlays its materials with private MIDs.
actors.set_selected_level_actors([target_actor])
bound = subsystem.get_preview_target()
assert bound, 'the click did not bind a preview target'
assert not subsystem.is_waiting_for_selection(), 'snap mode stayed armed after binding'
print('SNAPPED', target_actor.get_actor_label(), '| bound mesh', bound.get_name())
mid, bound = preview_material()
assert isinstance(mid, unreal.MaterialInstanceDynamic), f'overlay did not build a MID, got {mid}'
assert parent_of(mid) == authored[0], f'overlay sits on the wrong parent: {parent_of(mid)}'
assert not subsystem.is_effect_playing(), 'the overlay must not play before Add Effect'
print('OVERLAY ONLY OK', mid.get_path_name())

# 3. Add Effect starts it. Loop is chosen so the layer is still alive in the next command,
# which is what proves it repeats rather than expiring with its 0.2s duration.
subsystem.set_preview_playback(unreal.AscendMaterialPlayback.LOOP)
assert subsystem.get_preview_playback() == unreal.AscendMaterialPlayback.LOOP, \
    'the playback override was not recorded'
assert subsystem.play_preview_effect(controller), 'Add Effect did not start the layer'
assert subsystem.is_effect_playing()
mid, bound = preview_material()
assert abs(mid.get_scalar_parameter_value('RimIntensity') - 6.0) < 1e-4, \
    f'constant intensity not applied: {mid.get_scalar_parameter_value("RimIntensity")}'
assert abs(mid.get_scalar_parameter_value('RimExponentIn') - 2.0) < 1e-4, 'constant exponent not applied'
assert abs(mid.get_vector_parameter_value('RimColor').b - 0.2) < 1e-4, 'constant color not applied'
print('ADD EFFECT OK (loop)', mid.get_scalar_parameter_value('RimIntensity'))

# 4. Only the parameters whose switch is on follow their own curve. In curve mode the curve
# is the value, and its keys are seconds, so this one runs 6 down to 0 across the 0.2s
# duration the asset authors.
rim = rim_of(controller)
set_scalar_parameter(rim, 'rim_intensity', use_curve=True,
                     curve_text=curve_with_keys(6.0, 0.0, controller.get_editor_property('duration')))
set_rim(controller, rim)
print('INTENSITY CURVE ARMED (its effect on the MID is asserted by VerifyMaterialPreviewCurveLive)')

# 5. The MIDs belong to an ownerless transient component. The snapped actor may legitimately
# own a MaterialController of its own (Ascend base characters do), so the check is that we
# added none of ours to it.
preview_component = mid.get_outer()
assert isinstance(preview_component, unreal.AscendMaterialControllerComponent), \
    f'unexpected MID owner {preview_component}'
assert preview_component.get_owner() is None, 'the preview component belongs to an actor'
assert preview_component.get_outer().get_path_name().endswith('/Transient'), \
    f'preview component is not transient: {preview_component.get_outer().get_path_name()}'
attached = list(target_actor.get_components_by_class(unreal.AscendMaterialControllerComponent))
assert len(attached) == authored_component_count, \
    f'the preview added a component to the level actor: {len(attached)} != {authored_component_count}'
assert preview_component not in attached, 'the preview component was attached to the level actor'
level_actor_names = [actor.get_name() for actor in actors.get_all_level_actors()]
assert not [name for name in level_actor_names if name.startswith('MaterialPreview')], \
    f'the preview leaked an actor into the level: {level_actor_names}'
print('PRIVATE COMPONENT OK', preview_component.get_path_name(), '| level actors', len(level_actor_names))

unreal.EditorAssetLibrary.save_loaded_asset(controller)
print('MATERIAL_PREVIEW_FLOW_VERIFIED')
