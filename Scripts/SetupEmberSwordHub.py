"""Provide the approved hub Fire-selection entry; preserve existing crystals and their placement."""
import json
from pathlib import Path
import unreal

level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor()
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/StarterMap')
assert world
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendElementCrystal)
            and a.get_editor_property('element') == unreal.AscendElement.FIRE]
created = not existing
if created:
    cls = unreal.load_class(None, '/Game/Blueprints/Elements/BP_ElementCrystal_Fire.BP_ElementCrystal_Fire_C')
    assert cls
    crystal = actors.spawn_actor_from_class(cls, unreal.Vector(-220, -220, 0), unreal.Rotator())
    assert crystal
    crystal.set_actor_label('Roguelike_FireCrystal')
    crystal.set_folder_path('Roguelike/Element Selection')
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, '/Game/Maps/StarterMap')
else:
    crystal = existing[0]
report = {'status': 'passed', 'created': created, 'map': '/Game/Maps/StarterMap',
          'actor': crystal.get_actor_label(), 'location': list(crystal.get_actor_location().to_tuple()),
          'blueprint': crystal.get_class().get_path_name()}
Path(unreal.Paths.project_saved_dir(), 'EmberSwordHubSetup.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('EMBER_HUB_SETUP', report)
