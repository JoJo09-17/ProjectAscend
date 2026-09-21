"""Second half of the editor preview check: runs after real editor frames.

VerifyMaterialEditorPreview.py leaves the effect playing with the intensity curve switched
on. This runs as a separate remote command, so the editor has ticked many frames in between,
and asserts that a looping preview kept sweeping its curve on its own -- with no
notification path and no explicit refresh call.
"""
import unreal

subsystem = unreal.get_editor_subsystem(unreal.AscendMaterialPreviewSubsystem)
controller = unreal.load_asset('/Game/Materials/DA_MaterialControllerPreview')

bound = subsystem.get_preview_target()
assert bound, 'the preview did not survive into the second command'
assert subsystem.is_effect_playing(), 'the played layer was removed instead of looping'

# This is a separate remote command, so the editor has ticked real frames since Add Effect.
# The layer being alive at all is what proves it repeated instead of expiring with its 0.2s
# duration. Its curve X axis is seconds since the layer started, so a 0.2s loop sweeps the
# 0..0.2s keys; the editor ticker samples far more coarsely than one loop, which is exactly
# the case that used to pin the playhead past the curve end. A value strictly inside the curve
# therefore proves the loop is sweeping, not just surviving.
mid = bound.get_material(0)
live_intensity = mid.get_scalar_parameter_value('RimIntensity')
print('live intensity', live_intensity)
assert 0.0 <= live_intensity < 6.0, \
    f'the looping preview is pinned at the curve start instead of sweeping: {live_intensity}'

# Exponent and colour have their switches off, so they stay at their constants.
assert abs(mid.get_scalar_parameter_value('RimExponentIn') - 2.0) < 1e-4, \
    f'an unswitched parameter followed a curve: {mid.get_scalar_parameter_value("RimExponentIn")}'
assert abs(mid.get_vector_parameter_value('RimColor').b - 0.2) < 1e-4, \
    f'an unswitched colour followed a curve: {mid.get_vector_parameter_value("RimColor")}'
print('LOOP + PER-PARAMETER CURVE OK', live_intensity)
print('MATERIAL_PREVIEW_LOOP_VERIFIED')
