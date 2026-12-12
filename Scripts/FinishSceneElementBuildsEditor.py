"""Validate authored scene builds, save the project and leave StarterMap ready to play."""
import json
from pathlib import Path

import unreal


level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(), 'Finish PIE before final content validation.'
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
assert level.load_level('/Game/Maps/StarterMap')
catalog = unreal.load_asset('/Game/Roguelike/DA_BuildCatalog')
source_material = unreal.load_asset('/Game/Roguelike/Elements/M_SceneElementSource')
assert source_material and isinstance(source_material, unreal.Material)
assert source_material.get_editor_property('shading_model') == unreal.MaterialShadingModel.MSM_UNLIT
definitions = list(catalog.get_editor_property('builds'))
by_id = {str(item.get_editor_property('build_id')): item for item in definitions}
assert len(by_id) == len(definitions), 'Duplicate build IDs in catalog'
expected = {'Wind': 'GaleSword', 'Thunder': 'ConduitSword', 'Water': 'TideSword',
            'Fire': 'EmberSword', 'Earth': 'StoneSword'}
rows = []
for name, suffix in expected.items():
    build_id = 'Saber.' + name + '.' + suffix
    definition = by_id[build_id]
    assert definition.is_valid_definition(), build_id
    upgrades = list(definition.get_editor_property('upgrades'))
    assert len(upgrades) == 15 and len({str(u.get_editor_property('upgrade_id')) for u in upgrades}) == 15
    assert sum(bool(u.get_editor_property('capstone')) for u in upgrades) == 3
    profile = definition.get_editor_property('scene_resource_profile')
    assert profile
    recipes = list(profile.get_editor_property('recipes'))
    assert len(recipes) == 3 and {r.get_editor_property('skill_slot') for r in recipes} == {1, 2, 3}
    assert min(r.get_editor_property('mana_cost') for r in recipes) == 10.
    assert all(r.get_editor_property('element') == definition.get_editor_property('element') for r in recipes)
    rows.append(dict(build_id=build_id, title=str(definition.get_editor_property('display_name')),
                     definition=definition.get_path_name(), upgrades=len(upgrades),
                     resource_profile=profile.get_path_name()))

slime = unreal.load_asset('/Game/Characters/Enemies/Configuration/DA_Slime')
assert slime.get_editor_property('particle_count') == 128, 'Slime simulation tuning changed unexpectedly'
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
crystals = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendElementCrystal))
assert all(any(c.get_editor_property('element') == getattr(unreal.AscendElement, name.upper())
               for c in crystals) for name in expected), 'StarterMap is missing an element entry'
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
report = dict(status='passed', map=world.get_name(), builds=rows, total_upgrades=sum(r['upgrades'] for r in rows),
              slime_particles=128, source_material=source_material.get_path_name(), dirty_packages=[])
Path(unreal.Paths.project_saved_dir(), 'SceneElementBuildsFinalContent.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
print('SCENE_ELEMENT_BUILDS_READY_TO_PLAY')
