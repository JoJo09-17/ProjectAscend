"""清理探路过程中留在关卡里的测试宿主，并保存关卡。

    python Scripts/RunEditorPython.py Scripts/CleanupFluidWriterRigs.py
"""
import unreal

KEEP_TAGS = ('FluidWriterRig', 'FluidWriterTest', 'BonfireAnchorProbe', 'FluidWriterCompare')

actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

removed = []
for actor in list(actor_subsystem.get_all_level_actors()):
    class_name = actor.get_class().get_name()
    if class_name == 'AscendFluidWriterTestActor':
        removed.append('{} ({})'.format(actor.get_name(), class_name))
        actor_subsystem.destroy_actor(actor)
        continue
    if class_name == 'NiagaraActor' and actor.get_actor_label().startswith('AscendOrbPreview'):
        removed.append('{} (preview)'.format(actor.get_name()))
        actor_subsystem.destroy_actor(actor)
        continue

unreal.log('[Cleanup] removed {} actor(s): {}'.format(len(removed), removed))
if removed:
    unreal.log('[Cleanup] saved map: {}'.format(level_editor.save_current_level()))
unreal.log('CLEANUP_DONE')
