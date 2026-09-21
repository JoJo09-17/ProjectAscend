import unreal
print('editor world',unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world())
print('game world',unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world())
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    if isinstance(actor,unreal.FluidNinjaCppActor):
        component=actor.get_editor_property('NinjaLiveComponent')
        print(actor.get_path_name(), actor.get_class().get_name(), 'enabled',actor.get_editor_property('bEnableEditorPreview'),
              'running',actor.get_editor_property('bEditorPreviewRunning'),'steps',actor.get_editor_property('EditorPreviewSteps'),
              'disabled',actor.get_editor_property('DisableBlueprint'),'init',component.get_editor_property('InitDone'))
