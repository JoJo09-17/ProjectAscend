"""Select Fire in PIE and verify blade points reach Ninja's actual painter."""
import json
import time
import traceback
from pathlib import Path
import unreal


class WeaponFireCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor(), 'An existing PIE session must finish first'
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.phase = 'startup'
        self.hold_seconds = getattr(unreal, '_weapon_fire_hold_seconds', 1.)
        self.deadline = time.monotonic() + 60.
        self.report = {'status': 'running', 'samples': []}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def finish(self, status, error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.report.update(status=status, error=error)
        Path(unreal.Paths.project_saved_dir(), 'SaberWeaponNinjaPIE.json').write_text(json.dumps(self.report, indent=2), encoding='utf-8')
        self.level.editor_request_end_play()
        print('SABER_WEAPON_NINJA_PIE', status, error or '')

    def tick(self, dt):
        try:
            assert time.monotonic() < self.deadline, 'Weapon fire check timed out in ' + self.phase
            world = self.editor.get_game_world()
            if not world:
                return
            if self.phase == 'startup':
                self.pc = unreal.GameplayStatics.get_player_controller(world, 0)
                self.hero = self.pc.get_controlled_pawn() if self.pc else None
                if not self.hero:
                    return
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                self.elements = self.hero.get_component_by_class(unreal.AscendElementComponent)
                self.canvas = self.hero.get_component_by_class(unreal.FluidNinjaCppComponent)
                assert self.combat and self.elements and self.canvas
                assert not self.canvas.get_editor_property('bReceiveWindMotors'), 'Player canvas must ignore wind motors'
                assert self.combat.profile.get_name() == 'DA_Saber_Manny'
                if not self.canvas.get_editor_property('init_done'):
                    return
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendEnemyCharacter):
                    controller = enemy.get_controller()
                    brain = controller.get_component_by_class(unreal.BrainComponent) if controller else None
                    if brain:
                        brain.stop_logic('Weapon fire PIE check')
                    enemy.set_actor_enable_collision(False)
                if not self.elements.set_element(unreal.AscendElement.NONE):
                    return
                self.phase, self.until = 'none', time.monotonic() + 1.
            elif time.monotonic() >= self.until:
                assert not self.canvas.get_editor_property('bReceiveWindMotors'), 'Element switch re-enabled wind reception'
                assert self.canvas.get_editor_property('last_wind_motor_count') == 0
                row = {'phase': self.phase, 'blade_samples': self.combat.get_weapon_ninja_sample_count(),
                       'painter_points': len(self.canvas.get_editor_property('position_array')),
                       'element': str(self.elements.get_element())}
                self.report['samples'].append(row)
                if self.phase in ('fire', 'capture', 'fire_again'):
                    expected = (self.canvas.get_editor_property('brush_size') *
                                self.canvas.get_editor_property('trace_mesh_size_coeff') * .5 *
                                self.canvas.get_editor_property('global_brush_scale'))
                    sizes = list(self.canvas.get_editor_property('brush_size_array'))
                    assert len(sizes) == 12 and all(abs(size - expected) < 1.e-5 for size in sizes), (sizes, expected)
                    row['brush_radius'] = expected
                if self.phase == 'none':
                    assert row['blade_samples'] == 0
                    self.baseline = row['painter_points']
                    assert self.elements.set_element(unreal.AscendElement.FIRE)
                    self.phase, self.until = 'idle_fire', time.monotonic() + 1.
                elif self.phase == 'idle_fire':
                    assert row['blade_samples'] == 0, 'Idle fire must not trace the weapon'
                    wind = self.hero.get_component_by_class(unreal.AscendCharacterWindComponent)
                    assert wind.profile.get_editor_property('combat_only')
                    assert all(wind.get_motion_sample_velocity(i).length() < .001 for i in range(wind.get_motion_source_count()))
                    assert self.combat.request_attack(False)
                    self.phase, self.until = 'fire', time.monotonic() + .12
                elif self.phase == 'fire':
                    assert row['blade_samples'] == 12, row
                    assert row['painter_points'] >= self.baseline + 10, 'Blade samples did not reach the Ninja painter: ' + str(row)
                    fire = unreal.load_asset('/Game/Combat/Elements/DA_Elements').canvas_styles[unreal.AscendElement.FIRE]
                    assert self.canvas.loaded_preset_asset == fire.preset
                    unreal.SystemLibrary.execute_console_command(world, 'HighResShot 1 filename=SaberWeaponFire.png', self.pc)
                    # Runtime-only tuning verifies the blade follows the active canvas immediately.
                    original_size = fire.preset.get_editor_property('brush_size')
                    try:
                        fire.preset.set_editor_property('brush_size', original_size * .5)
                        assert self.canvas.apply_runtime_preset(fire.preset, fire.output_material, True)
                    finally:
                        fire.preset.set_editor_property('brush_size', original_size)
                    self.phase, self.until = 'capture', time.monotonic() + .12
                elif self.phase == 'capture':
                    self.combat.cancel_attack()
                    assert self.elements.set_element(unreal.AscendElement.WATER)
                    self.phase, self.until = 'water', time.monotonic() + 1.
                elif self.phase == 'water':
                    assert row['blade_samples'] == 0, row
                    if not self.elements.set_element(unreal.AscendElement.FIRE):
                        self.until = time.monotonic() + .2
                        return
                    assert self.combat.request_attack(False)
                    self.phase, self.until = 'fire_again', time.monotonic() + .12
                elif self.phase == 'fire_again':
                    assert row['blade_samples'] == 12
                    assert row['painter_points'] >= self.baseline + 10
                    self.combat.cancel_attack()
                    self.phase, self.until = 'cancelled', time.monotonic() + .3
                elif self.phase == 'cancelled':
                    assert row['blade_samples'] == 0, 'Cancellation must stop weapon inputs'
                    self.finish('passed')
        except Exception:
            self.finish('failed', traceback.format_exc())

unreal._weapon_fire_check = WeaponFireCheck()
