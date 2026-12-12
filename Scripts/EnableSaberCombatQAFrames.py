"""Temporarily allow editor ticks while automated combat QA runs in the background."""
import unreal
settings = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
if not hasattr(unreal, '_saber_qa_throttle_before'):
    unreal._saber_qa_throttle_before = settings.get_editor_property('bThrottleCPUWhenNotForeground')
settings.set_editor_property('bThrottleCPUWhenNotForeground', False)
print('SABER_QA_BACKGROUND_TICKS_ENABLED')
