"""Restore the two role references from the pre-existing role migration report."""
import json
from pathlib import Path
import unreal
roles = json.loads(Path(unreal.Paths.project_saved_dir(), 'FantasyRoleConfiguration.json').read_text())
for role in roles:
    if role['role'] not in ('Saber', 'Fighter'):
        continue
    player = unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_' + role['role'])
    expected = unreal.load_asset(role['profile'])
    assert player and expected
    current = player.get_editor_property('combat_profile')
    if current.get_path_name() == '/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny':
        player.set_editor_property('combat_profile', expected)
        assert unreal.EditorLoadingAndSavingUtils.save_packages([player.get_outer()], False)
    assert player.get_editor_property('combat_profile') == expected
    print('ROLE_PROFILE_RESTORED', player.get_path_name(), expected.get_path_name())
print('PIE_ACTIVE', unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
