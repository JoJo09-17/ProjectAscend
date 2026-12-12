"""Run in the UE editor with DevelopmentMap open to author the two local GPU probes."""
import unreal as u

editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
world = editor.get_editor_world()
assert world.get_path_name().startswith('/Game/Maps/DevelopmentMap.'), world
folder = '/Game/Tests/FlipCoupling'
assets = u.EditorAssetLibrary
assets.make_directory(folder)
path = folder + '/NS_CouplingProbe'
system = assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(
    '/NiagaraFluids/Templates/Liquid/2D/Systems/Grid2D_FLIP_Hose', path)
assert system
report = u.AscendFlipCouplingProbe.configure_test_system(system)
assert not any('ERROR' in line for line in report), list(report)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
for label, feedback, y in [('FLIP_AB_A_OneWay', False, 1430), ('FLIP_AB_B_Feedback', True, 1710)]:
    actor = next((a for a in actors.get_all_level_actors() if a.get_actor_label() == label), None)
    if actor is None:
        actor = actors.spawn_actor_from_class(u.AscendFlipCouplingProbe, u.Vector(440, y, 410))
    actor.modify()
    actor.set_actor_label(label)
    actor.set_editor_property('test_system', system)
    actor.set_editor_property('velocity_feedback', feedback)
assert u.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
print(list(report))


