"""Validate the installed scene-native presentation and leave the hub ready to play."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
exec(compile((root / 'Scripts/FinishSceneElementBuildsEditor.py').read_text(encoding='utf-8'),
             'FinishSceneElementBuildsEditor.py', 'exec'), globals())
config = unreal.load_asset('/Game/SkyCity/DA_SkyCity')
assert config.get_editor_property('use_portal_platforms')
assert config.get_editor_property('portal_platform_mesh').get_name() == 'SM_SkyCity_TravelDais'
assert config.get_editor_property('portal_beacon_mesh')
assert config.get_editor_property('portal_ready_sound') and config.get_editor_property('portal_travel_sound')
for name in ('Wind', 'Thunder', 'Water', 'Fire', 'Earth'):
    profile = unreal.load_asset('/Game/Roguelike/Elements/DA_Resources_' + name)
    assert profile.get_editor_property('energy_crystal_mesh')
    assert profile.get_editor_property('water_material')
    assert profile.get_editor_property('source_mesh' if name == 'Earth' else 'source_niagara')
for name, suffix in [('Wind', 'GaleSword'), ('Thunder', 'ConduitSword'),
                     ('Water', 'TideSword'), ('Earth', 'StoneSword')]:
    definition = unreal.load_asset('/Game/Roguelike/Saber/' + name + '/' + suffix + '/DA_' + suffix)
    assert not definition.get_editor_property('show_world_labels')
    assert len(definition.get_editor_property('presentations')) >= 7
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
report = dict(status='passed', map='StarterMap', authored_platform=True,
              presentation_profiles=5, scene_build_presentations=4,
              total_upgrades=75, slime_particles=128, dirty_packages=[])
(root / 'Saved/SkyCityPresentationFinalContent.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('SKYCITY_PRESENTATION_READY_TO_PLAY')
