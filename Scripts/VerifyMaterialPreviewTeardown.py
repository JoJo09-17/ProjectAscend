"""Third part of the editor preview check: restart, stop, and clean teardown.

Run through RunEditorPython.py after VerifyMaterialPreviewCurveLive.py. The Once/Loop timing
itself is covered deterministically by Ascend.Materials.LifeCurvePlayback; this part checks
the interaction guarantees: Add Effect restarts instead of stacking, Stop Effect keeps the
overlay bound, and clearing restores the authored materials and unbinds.
"""
import unreal

subsystem = unreal.get_editor_subsystem(unreal.AscendMaterialPreviewSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def parent_of(material):
    return material.get_editor_property('parent') if isinstance(material, unreal.MaterialInstanceDynamic) else material


def authored_of(component):
    return [parent_of(component.get_material(index)) for index in range(component.get_num_materials())]


bound = subsystem.get_preview_target()
assert bound, 'the preview did not survive into the third command'
authored = authored_of(bound)

# Keep looping so the restart check below cannot race the duration.
subsystem.set_preview_playback(unreal.AscendMaterialPlayback.LOOP)

# Add Effect after the loop was already playing must restart one layer, not stack a copy.
for _ in range(3):
    assert subsystem.play_preview_effect(None), 'Add Effect refused to restart the effect'
assert subsystem.is_effect_playing()
assert abs(bound.get_material(0).get_vector_parameter_value('RimColor').b - 0.2) < 1e-4, \
    'a stacked layer changed the constants'
print('ADD EFFECT RESTART OK')

# Stop keeps the overlay bound, so the effect can be played again without re-picking a model.
subsystem.stop_preview_effect()
assert not subsystem.is_effect_playing()
assert subsystem.get_preview_target() == bound, 'Stop Effect unbound the overlay'
assert subsystem.play_preview_effect(None), 'the stopped overlay could not be played again'
assert subsystem.is_effect_playing()
print('STOP AND REPLAY OK')

# Clearing restores the authored materials exactly and unbinds.
subsystem.clear_preview()
assert authored_of(bound) == authored, f'restore mismatch {[m.get_name() for m in authored_of(bound)]}'
assert subsystem.get_preview_target() is None
assert not subsystem.is_effect_playing()

# Selecting models after the preview is over must not touch their materials.
subsystem.set_preview_asset(None)
actors.set_selected_level_actors([])
assert authored_of(bound) == authored, 'a later selection changed the materials'
print('RESTORE OK', [material.get_name() for material in authored])
print('MATERIAL_PREVIEW_TEARDOWN_VERIFIED')
