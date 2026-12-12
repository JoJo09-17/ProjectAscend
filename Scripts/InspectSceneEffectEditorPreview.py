"""Inspect real editor/BP preview objects without starting PIE."""
import unreal
for actor in unreal.ObjectIterator(unreal.AscendSceneFluidActor):
    if actor.get_name().startswith("Default__"): continue
    world=actor.get_outer().get_outer()
    if not isinstance(world,unreal.World): continue
    ninja=actor.get_editor_property('ninja')
    print('SCENE_EDITOR_PREVIEW',actor.get_path_name(),'world',world.get_path_name(),
        'enabled',ninja.get_editor_property('enable_editor_preview'),
        'running',ninja.get_editor_property('editor_preview_running'),
        'steps',ninja.get_editor_property('editor_preview_steps'),
        'density',ninja.get_editor_property('editor_preview_density'))
