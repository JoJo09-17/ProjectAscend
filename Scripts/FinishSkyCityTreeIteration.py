import unreal
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
# Capture helpers are temporary; restore visibility before saving the final map.
try:
    unreal.unregister_slate_post_tick_callback(handle)
except (NameError,Exception):
    pass
try:
    for comp in hidden:
        if unreal.is_valid(comp): comp.set_visibility(True)
    if unreal.is_valid(camera): actors.destroy_actor(camera)
except NameError:
    pass
target=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendCompositionActor) and a.actor_has_tag('AscendComposition_SkyCity_v1'))
actors.set_selected_level_actors([target])
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
print('TREE_ITERATION_SAVED',len(target.get_editor_property('records')[target.get_editor_property('active_record')].get_editor_property('items')))
