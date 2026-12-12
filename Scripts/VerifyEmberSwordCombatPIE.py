"""Actual Saber montage/notifies/blade/GAS -> Ember core on naturally spawned GPU slimes.

AI, positioning and element selection are temporary fixtures. No authored assets are edited.
Native tests cover upgrade interactions; this checks the actual combat integration and visuals.
"""
import ast
import json
import time
import traceback
from pathlib import Path
import unreal

source_path = Path(unreal.Paths.project_dir(), 'Scripts/VerifySlimeSkyCityPIE.py')
source = source_path.read_text(encoding='utf-8-sig').replace("'SlimeSkyCityPIE.json'", "'EmberSwordCombatPIE.json'")
tree = ast.parse(source)
ns = {'__name__': '_ember_sword_fixture'}
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n, (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef))], type_ignores=[]), str(source_path), 'exec'), ns)


class EmberSwordCheck(ns['SlimeSkyCityCheck']):
    def prepare(self, heavy=False):
        self.pc.set_actor_tick_enabled(False)
        self.combat.cancel_attack()
        self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance().montage_stop(0.)
        move = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        move.stop_movement_immediately()
        own_half = self.hero.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        other_half = self.target.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        center = self.target.get_actor_location()
        main = next((x for x in self.sim.get_fragment_states() if x.controlled), None)
        x, y = (main.center.x, main.center.y) if main else (center.x, center.y)
        self.hero.set_actor_location(unreal.Vector(x - 110., y, center.z + own_half - other_half + 2.), False, True)
        self.hero.set_actor_rotation(unreal.Rotator(0, 0, 0), True)
        self.pc.set_control_rotation(unreal.Rotator(0, 0, 0))
        move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        self.heavy = heavy
        self.until = self.now() + .15
        self.phase_to('ember_ready')

    def tick(self, dt):
        if self.closed or getattr(self, '_busy', False):
            return
        self._busy = True
        try:
            if self.phase == 'travel':
                world = self.editor.get_game_world()
                if world and 'L_SkyCity' in world.get_path_name():
                    pc = unreal.GameplayStatics.get_player_controller(world, 0)
                    pawn = pc.get_controlled_pawn() if pc else None
                    if pawn:
                        pawn.get_component_by_class(unreal.AscendElementComponent).set_element(unreal.AscendElement.FIRE)
            if self.phase in ('startup', 'travel', 'enter_room', 'spawn', 'ground', 'screenshot'):
                super().tick(dt)
                return
            assert time.monotonic() < self.deadline and time.monotonic() < self.phase_deadline, self.phase
            now = self.now()
            if self.phase == 'launch_ready' and now >= self.action_at:
                self.build = self.hero.get_component_by_class(unreal.AscendBuildComponent)
                self.runtime = self.build.get_runtime()
                assert isinstance(self.runtime, unreal.AscendEmberBuildRuntime), 'Fire Saber core did not activate'
                self.sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                self.widget = self.target.get_component_by_class(unreal.WidgetComponent).get_user_widget_object()
                self.report['build'] = self.build.get_active_definition().get_path_name()
                self.report['particle_count'] = self.sim.get_simulation_particle_count()
                self.report['combat_driver'] = 'request_attack -> actual montage notify -> blade sweep -> GAS -> build event'
                self.hit_index = 0
                self.prepare()
            elif self.phase == 'ember_ready' and now >= self.until:
                self.before = self.widget.get_current_health()
                self.explosions_before = self.runtime.get_detonation_count()
                assert self.before > 0
                assert self.combat.request_attack(self.heavy), 'Actual attack refused'
                self.case = {'name': 'heavy_detonation' if self.heavy else 'light_ember_%d' % (self.hit_index + 1),
                             'health_before': self.before, 'passed': False}
                self.report['cases'].append(self.case)
                self.phase_to('ember_wait', 8.)
            elif self.phase == 'ember_wait':
                hp = self.widget.get_current_health()
                if hp < self.before:
                    stacks = self.runtime.get_ember_stacks(self.target)
                    self.case.update(health_after=hp, stacks=stacks, detonations=self.runtime.get_detonation_count())
                    if not self.heavy:
                        self.hit_index += 1
                        assert stacks == self.hit_index, (self.hit_index, stacks)
                        assert self.runtime.get_detonation_count() == 0
                        self.case['passed'] = True
                        if self.hit_index == 3:
                            self.pc.set_actor_tick_enabled(True)
                            self.begin_shot('ember_three_stacks', 'ember_heavy_prepare')
                        else:
                            self.until = now + .5
                            self.phase_to('ember_next')
                    else:
                        assert self.runtime.get_detonation_count() == self.explosions_before + 1
                        assert stacks == 0
                        self.case['explosion_damage'] = self.runtime.get_explosion_damage()
                        assert self.case['explosion_damage'] > 0
                        assert self.sim.is_gpu_active()
                        self.case['gpu'] = json.loads(self.sim.get_gpu_statistics())
                        assert self.case['gpu']['cpu_solver_steps'] == 0 and self.case['gpu']['overflow_flags'] == 0
                        self.case['passed'] = True
                        self.pc.set_actor_tick_enabled(True)
                        self.begin_shot('ember_actual_detonation', 'ember_done')
            elif self.phase == 'ember_next' and now >= self.until:
                self.prepare()
            elif self.phase == 'ember_heavy_prepare' and now >= self.action_at:
                assert self.runtime.get_ember_stacks(self.target) == 3, 'Embers expired before heavy fixture'
                self.prepare(True)
            elif self.phase == 'ember_done':
                self.report['status'] = 'needs_visual_review'
                self.close()
            self.write()
        except Exception:
            self.close(traceback.format_exc())
        finally:
            self._busy = False


previous = getattr(unreal, '_ember_sword_check', None)
assert previous is None or previous.closed
unreal._ember_sword_check = EmberSwordCheck()
