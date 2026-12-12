"""Real SkyCity main/remote-fragment blade hits with connectivity-gated glow.

The strong initial cut is fixture preparation only. Both flash events must come
from actual player montages/notifies/sweeps. Inspect the emitted main-viewport
images to confirm the unstruck body remains blue. No asset is changed.
"""
import json
import math
import time
import traceback
from pathlib import Path
import unreal

path = Path(unreal.Paths.project_dir(), 'Scripts/VerifySlimeImpactSkyCityPIE.py')
source = path.read_text(encoding='utf-8-sig').split('previous_impact_sky =')[0]
source = source.replace("'SlimeImpactSkyCityPIE.json'", "'SlimeFlashIsolationPIE.json'")
namespace = {'__name__': '_slime_flash_isolation_fixture'}
exec(compile(source, str(path), 'exec'), namespace)


class SlimeFlashIsolationCheck(namespace['SlimeImpactSkyCheck']):
    def prepare_strike(self):
        states = self.sim.get_fragment_states()
        main = next(s for s in states if s.controlled)
        if self.pass_index == 0:
            selected = main
        else:
            candidates = [s for s in states if not s.controlled and s.particle_count >= 8
                          and (s.center - main.center).length() > 150.]
            assert candidates, 'No persistent remote detached body available for the direct-hit check.'
            selected = max(candidates, key=lambda s: (s.center - main.center).length())
        self.contact_kind = 'main' if self.pass_index == 0 else 'detached'
        self.selected_before = {'center': selected.center.to_tuple(), 'id': selected.id,
                                'controlled': selected.controlled, 'particles': selected.particle_count,
                                'distance_to_main_cm': (selected.center - main.center).length()}
        direction = unreal.Vector(1, 0, 0) if self.pass_index == 0 else main.center - selected.center
        direction.z = 0
        direction = direction / direction.length()
        position = selected.center - direction * 120.
        floor = self.trace_floor(position.to_tuple())
        assert floor, 'No actual island terrain beneath the player approach.'
        position.z = floor[2] + self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height() + 3
        self.pc.set_actor_tick_enabled(False)
        self.combat.cancel_attack()
        self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance().montage_stop(0.)
        movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        movement.stop_movement_immediately()
        yaw = math.degrees(math.atan2(direction.y, direction.x))
        self.hero.set_actor_location(position, False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, yaw, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, yaw, 0))
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.until = self.now() + .35
        self.phase_to('impact_settle')

    def tick(self, dt):
        if self.closed:
            return
        if self.phase in ('startup', 'travel', 'enter_room', 'spawn', 'ground', 'screenshot'):
            super().tick(dt)
            return
        try:
            now = self.now() if self.world else 0
            if self.phase == 'launch_ready' and now >= self.action_at and not getattr(self, 'fixture_ready', False):
                self.sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
                self.sim.force_cut_split(self.sim.get_controlled_center_world(), unreal.Vector(1, 0, 0), 120., 24., True)
                self.until = now + 2.
                self.phase_to('isolation_fixture')
                return
            if self.phase == 'isolation_fixture':
                assert time.monotonic() < self.phase_deadline
                if now < self.until:
                    return
                states = self.sim.get_fragment_states()
                assert len(states) >= 2, 'Strong-cut fixture did not retain independent visible bodies.'
                self.report['fixture'] = {'kind': 'ForceCutSplit only prepares disconnected physical bodies; it cannot satisfy a real-hit case',
                    'particles': self.sim.get_simulation_particle_count(),
                    'fragments': [{'center': s.center.to_tuple(), 'controlled': s.controlled, 'particles': s.particle_count} for s in states]}
                self.fixture_ready = True
                self.phase_to('launch_ready')
            if self.phase == 'impact_wait':
                assert time.monotonic() < self.phase_deadline
                health = self.widget.get_current_health()
                stats = json.loads(self.sim.get_gpu_statistics())
                if health < self.health_before and not hasattr(self, 'flash_revision'):
                    assert self.feedback.get_played_impulse_count() - self.feedback_before == 1
                    assert self.materials.get_active_controller_count() == 1
                    self.materials.set_externally_driven_playback(True)
                    self.flash_revision = stats['completed_revision']
                    self.case.update(name=self.contact_kind + '_hit_only_struck_body_glows',
                        selected_before=self.selected_before, health_after=health,
                        flash_playhead_paused_for_screenshot=True)
                if hasattr(self, 'flash_revision') and stats['completed_revision'] >= self.flash_revision + 3:
                    assert stats['active'] and stats['cpu_solver_steps'] == 0 and stats['overflow_flags'] == 0
                    self.case.update(gpu=stats, impulses=1, peak_rim=self.mid.get_scalar_parameter_value('RimIntensity'),
                        after=[{'center': s.center.to_tuple(), 'controlled': s.controlled, 'particles': s.particle_count}
                               for s in self.sim.get_fragment_states()])
                    del self.flash_revision
                    self.pc.set_actor_tick_enabled(True)
                    self.begin_shot(self.contact_kind + '_hit_local_flash', 'resume_flash')
                return
            if self.phase == 'reset_body' and now >= self.action_at:
                # Keep the already detached geometry: the next actual attack must hit it directly.
                self.pass_index = 1
                self.prepare_strike()
                return
            super().tick(dt)
        except Exception:
            self.close(traceback.format_exc())


previous_flash_check = getattr(unreal, '_slime_flash_isolation_check', None)
assert previous_flash_check is None or previous_flash_check.closed
unreal._slime_flash_isolation_check = SlimeFlashIsolationCheck()
