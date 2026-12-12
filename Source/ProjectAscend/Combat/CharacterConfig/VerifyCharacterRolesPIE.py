"""Smoke-test the actual possessed player after configuration migration. AI spawning is covered by native automation."""
import json, time, traceback
from pathlib import Path
import unreal

class RoleCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        editor_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        placed = [a for a in unreal.GameplayStatics.get_all_actors_of_class(editor_world, unreal.AscendPlayerCharacter)
                  if a.get_editor_property('auto_possess_player') == unreal.AutoReceiveInput.PLAYER0]
        assert len(placed) <= 1, 'Multiple placed players claim Player 0'
        self.expected_actor_name = placed[0].get_name() if placed else None
        if placed:
            self.expected_profile = placed[0].get_editor_property('player_profile')
        else:
            gm = editor_world.get_world_settings().get_editor_property('default_game_mode')
            pawn_class = unreal.get_default_object(gm).get_editor_property('default_pawn_class')
            self.expected_profile = unreal.get_default_object(pawn_class).get_editor_property('player_profile')
        self.expected_combat = self.expected_profile.get_editor_property('combat_profile')
        self.deadline = time.monotonic()+60
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def tick(self, dt):
        try:
            world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
            pc = unreal.GameplayStatics.get_player_controller(world, 0) if world else None
            player = pc.get_controlled_pawn() if pc else None
            if not player:
                assert time.monotonic() < self.deadline, 'PIE player timeout'
                return
            profile = player.get_resolved_character_profile()
            assert isinstance(profile, unreal.AscendPlayerCharacterProfile)
            assert profile == self.expected_profile
            if self.expected_actor_name:
                assert player.get_name() == self.expected_actor_name, 'GameMode pawn replaced the placed player'
                assert len(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)) == 1, 'Duplicate player spawned'
            assert player.get_component_by_class(unreal.AscendMeleeCombatComponent).get_editor_property('profile') == self.expected_combat
            rows = [{'actor': player.get_path_name(), 'profile': profile.get_path_name(),
                     'combat': self.expected_combat.get_path_name()}]
            result = {'status': 'passed', 'actors': rows}
        except Exception:
            result = {'status': 'failed', 'error': traceback.format_exc()}
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.level.editor_request_end_play()
        Path(unreal.Paths.project_saved_dir(), 'CharacterRoleSplitPIE.json').write_text(json.dumps(result, indent=2))
        print('CHARACTER_ROLES_PIE', result)

unreal._character_role_check = RoleCheck()
