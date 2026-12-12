"""Read back every migrated profile and BP; validate role boundaries and saved values."""
import json, math
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
before = json.loads((saved/'CharacterRoleSplitBefore.json').read_text(encoding='utf-8'))
migration = json.loads((saved/'CharacterRoleSplitMigration.json').read_text())
player_only = set('player3c_profile input_mapping smooth_camera_follow camera_collision camera_follow_speed camera_follow_max_distance camera_arm_length camera_fov'.split())
enemy_only = {'dragon_profile', 'emissary_profile'}
report = {'profiles': 0, 'blueprints': 0, 'instances': 0, 'fields': 0}

for row in migration['profiles']:
    profile = unreal.load_asset(row['new'])
    assert isinstance(profile, unreal.AscendPlayerCharacterProfile if row['role'] == 'player' else unreal.AscendEnemyCharacterProfile)
    excluded = enemy_only if row['role'] == 'player' else player_only
    for field in excluded:
        try:
            profile.get_editor_property(field)
        except Exception:
            pass
        else:
            raise AssertionError('Cross-role field is still exposed: '+field)
    for field, expected in before['profiles'][row['old']].items():
        if field in excluded:
            continue
        actual = profile.get_editor_property(field)
        if 'object' in expected:
            assert actual and actual.get_path_name() == expected['object'], (row, field)
        elif 'struct' in expected:
            assert actual.export_text() == expected['struct'], (row, field)
        elif 'enum' in expected:
            assert actual.name == expected['enum'], (row, field)
        elif isinstance(expected['value'], float):
            assert math.isclose(actual, expected['value'], abs_tol=1e-5), (row, field)
        else:
            assert actual == expected['value'], (row, field)
        report['fields'] += 1
    report['profiles'] += 1

def check(actor, role):
    profile = actor.get_editor_property('player_profile' if role == 'player' else 'enemy_profile')
    assert isinstance(profile, unreal.AscendPlayerCharacterProfile if role == 'player' else unreal.AscendEnemyCharacterProfile)
    assert actor.get_resolved_character_profile() == profile
    assert actor.apply_character_profile()
    if isinstance(actor, unreal.AscendElementalDragon):
        assert actor.get_editor_property('dragon_profile') == profile.get_editor_property('dragon_profile')
    elif isinstance(actor, unreal.AscendElementalEmissary):
        assert actor.get_editor_property('emissary_profile') == profile.get_editor_property('emissary_profile')
    else:
        assert actor.get_component_by_class(unreal.AscendMeleeCombatComponent).get_editor_property('profile') == profile.get_editor_property('combat_profile')

for row in migration['blueprints'] + [
        {'asset': '/Game/Blueprints/BP_AscendSaber', 'role': 'player'},
        {'asset': '/Game/Blueprints/BP_AscendArcher', 'role': 'player'}]:
    cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(row['asset']))
    check(cdo, row['role'])
    report['blueprints'] += 1
for name in ['Saber', 'Archer', 'Fighter']:
    p = unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_'+name)
    assert isinstance(p, unreal.AscendPlayerCharacterProfile)
    assert p.get_editor_property('combat_profile').get_editor_property('combat_style').name == name.upper()
    assert p.get_editor_property('input_mapping'), name
for path, bindings in before['maps'].items():
    assert unreal.EditorLoadingAndSavingUtils.load_map(path)
    actors = {a.get_name(): a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()}
    for name, binding in bindings.items():
        check(actors[name], binding['role'])
        report['instances'] += 1
assert unreal.EditorLoadingAndSavingUtils.load_map(before['original_map'])
(saved/'CharacterRoleSplitVerification.json').write_text(json.dumps(report, indent=2))
print('CHARACTER_ROLES_VERIFIED', report)
