"""Actual SkyCity blade hits and main-viewport hit-flash images.

Reuses natural dungeon spawning. Only the flash playhead is briefly paused for
its screenshot; real-time fade/refresh/death are tested by the companion suite.
No authored asset is changed. Run through RunEditorPython.py.
"""
import ast
import json
import time
import traceback
from pathlib import Path
import unreal

source_path = Path(unreal.Paths.project_dir(), 'Scripts/VerifySlimeSkyCityPIE.py')
source = source_path.read_text(encoding='utf-8-sig').replace(
    "'SlimeSkyCityPIE.json'", "'SlimeImpactSkyCityPIE.json'")
tree = ast.parse(source)
namespace = {'__name__': '_slime_impact_sky_fixture'}
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,
    (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef))], type_ignores=[]),
    str(source_path), 'exec'), namespace)


class SlimeImpactSkyCheck(namespace['SlimeSkyCityCheck']):
    def prepare_strike(self):
        self.pc.set_actor_tick_enabled(False)
        self.combat.cancel_attack()
        self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance().montage_stop(0.)
        movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        movement.stop_movement_immediately()
        hero_half = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        target_half = self.target.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        location = self.target.get_actor_location() + unreal.Vector(-120, 0, hero_half - target_half + 2)
        self.hero.set_actor_location(location, False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, 0, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, 0, 0))
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.until = self.now() + .6
        self.phase_to('impact_settle')

    def tick(self, dt):
        if self.closed:
            return
        if self.phase in ('startup', 'travel', 'enter_room', 'spawn', 'ground', 'screenshot'):
            super().tick(dt)
            return
        try:
            assert time.monotonic() < self.deadline and time.monotonic() < self.phase_deadline
            now = self.now()
            if self.phase == 'launch_ready' and now >= self.action_at:
                self.sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
                self.materials = self.target.get_component_by_class(unreal.AscendMaterialControllerComponent)
                self.feedback = self.hero.get_component_by_class(unreal.AscendCombatFeedbackComponent)
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                self.widget = self.target.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
                self.pass_index = 0
                self.prepare_strike()
            elif self.phase == 'impact_settle' and now >= self.until:
                self.mid = self.materials.get_dynamic_material(0)
                assert self.mid and self.sim.get_rendered_surface().get_material(0) == self.mid
                assert abs(self.mid.get_scalar_parameter_value('RimIntensity')) < .001
                self.health_before = self.widget.get_current_health()
                self.feedback_before = self.feedback.get_played_impulse_count()
                self.case = {'name': 'actual_skycity_blade_hit' if self.pass_index == 0 else 'gpu_surface_reset_then_actual_hit',
                    'driver': 'real request_attack -> montage notify -> blade sweep -> GAS',
                    'passed': False, 'health_before': self.health_before,
                    'particle_count': self.sim.get_simulation_particle_count(), 'samples': []}
                self.report['cases'].append(self.case)
                assert self.combat.request_attack(False)
                self.phase_to('impact_wait')
            elif self.phase == 'impact_wait':
                health = self.widget.get_current_health()
                rim = self.mid.get_scalar_parameter_value('RimIntensity')
                self.case['samples'].append({'time': now, 'health': health, 'rim': rim,
                    'layers': self.materials.get_active_controller_count()})
                if health < self.health_before:
                    impulses = self.feedback.get_played_impulse_count() - self.feedback_before
                    assert rim > .01 and self.materials.get_active_controller_count() == 1
                    assert impulses == 1 and self.feedback.get_active_rumble_handle() > 0
                    shake = self.feedback.get_active_shake()
                    pattern = shake.get_impulse_pattern() if shake else None
                    assert pattern
                    target_scale = self.target.get_slime_profile().get_editor_property('hit_feedback_scale')
                    profile = self.combat.get_editor_property('profile')
                    attack_scale = profile.get_editor_property('light_attacks')[0].hit_feedback_scale
                    normal = self.feedback.get_editor_property('hit_landed').shake_location_amplitude
                    finisher = self.feedback.get_editor_property('finisher_hit_landed').shake_location_amplitude
                    camera_scale = self.feedback.get_editor_property('camera_shake_scale')
                    expected = [value * target_scale * attack_scale * camera_scale for value in (normal, finisher)]
                    amplitude = pattern.get_editor_property('location_amplitude')
                    assert any(abs(amplitude - value) < .001 for value in expected), (amplitude, expected)
                    for actor in self.actors:
                        if actor != self.target:
                            other_mid = actor.get_component_by_class(unreal.AscendMaterialControllerComponent).get_dynamic_material(0)
                            assert other_mid and abs(other_mid.get_scalar_parameter_value('RimIntensity')) < .001
                    self.case.update(health_after=health, peak_rim=rim, impulses=impulses,
                        rumble_handle=self.feedback.get_active_rumble_handle(), hit_feedback_scale=target_scale,
                        camera_amplitude=amplitude, flash_playhead_paused_for_screenshot=True,
                        gpu=json.loads(self.sim.get_gpu_statistics()))
                    self.materials.set_externally_driven_playback(True)
                    self.pc.set_actor_tick_enabled(True)
                    self.begin_shot('actual_hit_flash_%d' % self.pass_index, 'resume_flash')
            elif self.phase == 'resume_flash' and now >= self.action_at:
                self.pc.set_actor_tick_enabled(False)
                self.materials.set_externally_driven_playback(False)
                duration = self.target.get_slime_profile().get_editor_property('hit_reaction_material').get_editor_property('duration')
                self.until = now + duration + .2
                self.phase_to('impact_fade')
            elif self.phase == 'impact_fade' and now >= self.until:
                assert self.materials.get_active_controller_count() == 0
                assert abs(self.mid.get_scalar_parameter_value('RimIntensity')) < .001
                assert self.feedback.get_played_impulse_count() - self.feedback_before == 1
                assert self.sim.get_rendered_surface().get_material(0) == self.mid
                self.case.update(passed=True, fade_rim=self.mid.get_scalar_parameter_value('RimIntensity'))
                self.pc.set_actor_tick_enabled(True)
                self.begin_shot('actual_hit_faded_%d' % self.pass_index,
                                'reset_body' if self.pass_index == 0 else 'complete')
            elif self.phase == 'reset_body' and now >= self.action_at:
                previous_surface = self.sim.get_rendered_surface()
                self.sim.reset_simulation_to_initial()
                assert self.sim.is_gpu_active() and self.sim.get_rendered_surface() != previous_surface
                assert self.sim.get_rendered_surface().get_material(0) == self.materials.get_dynamic_material(0)
                self.pass_index = 1
                self.prepare_strike()
            self.write()
        except Exception:
            self.close(traceback.format_exc())

    def close(self, error=None):
        materials = getattr(self, 'materials', None)
        if materials and unreal.SystemLibrary.is_valid(materials):
            materials.set_externally_driven_playback(False)
        super().close(error)


previous_impact_sky = getattr(unreal, '_slime_impact_sky_check', None)
assert previous_impact_sky is None or previous_impact_sky.closed
unreal._slime_impact_sky_check = SlimeImpactSkyCheck()
