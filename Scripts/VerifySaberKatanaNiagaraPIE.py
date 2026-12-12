"""Check notify FX spawning, blade attachment and cleanup in the real player."""
import json
import time
import traceback
from pathlib import Path
import unreal

class Check:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.phase = 'startup'
        self.deadline = time.monotonic() + 40
        self.report = {'status': 'running', 'checks': []}
        self.names = {'NS_Katana_LightAttack_001', 'NS_Katana_Trail'}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def finish(self, error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.report.update(status='failed' if error else 'passed', error=error)
        Path(unreal.Paths.project_saved_dir(), 'SaberKatanaNiagaraPIE.json').write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        self.level.editor_request_end_play()
        print('SABER_KATANA_FX_PIE', self.report)

    def effects(self):
        return [c for c in self.hero.get_components_by_class(unreal.NiagaraComponent)
                if c.get_asset() and c.get_asset().get_name() in self.names and c.is_active()]

    def tick(self, dt):
        try:
            now = time.monotonic()
            assert now < self.deadline, self.phase
            world = self.editor.get_game_world()
            if not world:
                return
            if self.phase == 'startup':
                pc = unreal.GameplayStatics.get_player_controller(world, 0)
                self.hero = pc.get_controlled_pawn() if pc else None
                if not self.hero:
                    return
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                assert self.combat.profile.get_name() == 'DA_Saber_Manny', (self.hero.get_class().get_path_name(), self.combat.profile.get_path_name())
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnemyCharacter):
                    controller = enemy.get_controller()
                    brain = controller.get_component_by_class(unreal.BrainComponent) if controller else None
                    if brain:
                        brain.stop_logic('Katana Niagara verification')
                    enemy.set_actor_enable_collision(False)
                self.phase, self.until = 'idle', now + 1
            elif self.phase == 'idle' and now >= self.until:
                assert not self.effects(), 'Idle must not spawn Katana FX'
                assert self.combat.request_attack(False)
                self.phase = 'light'
            elif self.phase in ('light', 'heavy'):
                effects = self.effects()
                if {c.get_asset().get_name() for c in effects} != self.names:
                    return
                assert len(effects) == 2, 'Duplicate FX within one swing'
                for c in effects:
                    assert str(c.get_attach_socket_name()) == 'hand_r'
                    assert c.get_attach_parent() == self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
                self.report['checks'].append(self.phase + ': both systems attached to hand_r')
                self.combat.cancel_attack()
                self.phase, self.until = self.phase + '_cancel', now + .4
            elif self.phase == 'light_cancel' and now >= self.until:
                assert not self.effects(), 'Light cancellation left emitters spawning'
                if not self.combat.request_attack(True):
                    return
                self.report['checks'].append('light cancellation cleaned up')
                self.phase = 'heavy'
            elif self.phase == 'heavy_cancel' and now >= self.until:
                assert not self.effects(), 'Heavy cancellation left emitters spawning'
                self.report['checks'].append('heavy cancellation cleaned up')
                self.finish()
        except Exception:
            self.finish(traceback.format_exc())

unreal._katana_fx_check = Check()
