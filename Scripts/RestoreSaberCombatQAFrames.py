"""Restore the editor background throttle after standalone Saber automation."""
import unreal

if hasattr(unreal, '_saber_qa_throttle_before'):
    settings = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
    settings.set_editor_property('bThrottleCPUWhenNotForeground', unreal._saber_qa_throttle_before)
    del unreal._saber_qa_throttle_before
print('SABER_QA_BACKGROUND_TICKS_RESTORED')
