"""Real montage/notify/sweep hits: Slime flash, rumble, whiffs, combo and death.

Reuses the grounded player-combat fixture without changing any authored asset.
Run through RunEditorPython.py after SetupSlimeImpactFeedback.py.
"""
import ast
import json
import time
import traceback
from pathlib import Path
import unreal

source_path = Path(unreal.Paths.project_dir(), 'Scripts/VerifySlimePlayerCombatPIE.py')
source = source_path.read_text(encoding='utf-8-sig').replace(
    "'SlimePlayerCombatPIE.json'", "'SlimeImpactFeedbackPIE.json'").replace(
    'len(self.row[\'strikes\']) >= 6', 'len(self.row[\'strikes\']) >= 12')
tree = ast.parse(source)
namespace = {'__name__': '_slime_impact_fixture'}
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,
    (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef))], type_ignores=[]),
    str(source_path), 'exec'), namespace)


class SlimeImpactFeedbackCheck(namespace['SlimePlayerCombatCheck']):
    CASES = namespace['SlimePlayerCombatCheck'].CASES + (('rapid_light_combo', 120., False, True),)

    def begin_case(self):
        if hasattr(self, 'row') and self.row.get('name'):
            self.finish_feedback_case()
        super().begin_case()
        if self.closed:
            return
        self.feedback = self.hero.get_component_by_class(unreal.AscendCombatFeedbackComponent)
        self.materials = self.target.get_component_by_class(unreal.AscendMaterialControllerComponent)
        self.sim = self.target.get_component_by_class(unreal.SlimeSimulationComponent)
        self.feedback_before = self.feedback.get_played_impulse_count()
        self.feedback_health = None
        self.last_damage_at = None
        self.row['feedback'] = {'impulses_before': self.feedback_before, 'damage_events': 0,
            'flash_seen': False, 'max_layers': 0, 'max_rim': 0., 'rumble_handles': [],
            'samples': [], 'rapid_inputs': []}
        self.next_rapid = .06

    def sample(self):
        super().sample()
        now = unreal.GameplayStatics.get_time_seconds(self.world)
        health = self.widget.get_current_health()
        record = self.row['feedback']
        if self.feedback_health is not None and health < self.feedback_health - .001:
            record['damage_events'] += 1
            self.last_damage_at = now
        self.feedback_health = health
        mid = self.materials.get_dynamic_material(0)
        assert mid and self.sim.get_rendered_surface().get_material(0) == mid, 'Flash MID is not on the actual visible body.'
        rim = mid.get_scalar_parameter_value('RimIntensity')
        layers = self.materials.get_active_controller_count()
        impulse_count = self.feedback.get_played_impulse_count()
        rumble = self.feedback.get_active_rumble_handle()
        record['max_rim'] = max(record['max_rim'], rim)
        record['max_layers'] = max(record['max_layers'], layers)
        record['flash_seen'] |= health > 0 and rim > .01 and layers == 1
        if impulse_count > self.feedback_before and rumble not in record['rumble_handles']:
            record['rumble_handles'].append(rumble)
        record['samples'].append({'time': now, 'health': health, 'rim': rim, 'layers': layers,
            'impulses': impulse_count, 'rumble_handle': rumble, 'gpu': self.sim.is_gpu_active()})
        if self.target.is_dead():
            assert layers == 0 and abs(rim) < .001, 'Corpse retained a hit flash.'

    def finish_feedback_case(self):
        record = self.row['feedback']
        played = self.feedback.get_played_impulse_count() - self.feedback_before
        record['impulses_played'] = played
        errors = []
        if self.row['expected_damage']:
            if record['damage_events'] < 1 or played != record['damage_events']:
                errors.append('Expected exactly one impulse per actual health-loss event: %d impulses, %d health events.' % (played, record['damage_events']))
            if not record['flash_seen'] or record['max_layers'] != 1:
                errors.append('Damage did not refresh a single visible flash layer.')
            if not any(handle > 0 for handle in record['rumble_handles']):
                errors.append('No actual dynamic force-feedback handle was allocated.')
            if self.row['name'] == 'rapid_light_combo' and record['damage_events'] < 2:
                errors.append('Buffered rapid input did not connect at least two real strikes.')
        elif played or record['flash_seen']:
            errors.append('Whiff/cancel played feedback without damaging the target.')
        record['errors'] = errors
        record['passed'] = not errors
        self.row['passed'] &= record['passed']
        if errors:
            self.row['feedback_failure'] = errors

    def tick(self, dt):
        if not self.closed and getattr(self, 'phase', '') == 'swing' and self.row['name'] == 'rapid_light_combo':
            elapsed = unreal.GameplayStatics.get_time_seconds(self.world) - self.attack_started
            if self.next_rapid <= .18 and elapsed >= self.next_rapid:
                accepted = self.combat.request_attack(False)
                self.row['feedback']['rapid_inputs'].append({'elapsed': elapsed, 'accepted': accepted})
                self.next_rapid += .06
        if not self.closed and self.phase == 'finish_case' and self.last_damage_at is not None:
            duration = self.target.get_slime_profile().get_editor_property('hit_reaction_material').get_editor_property('duration')
            self.finish_at = max(self.finish_at, self.last_damage_at + duration + .05)
        super().tick(dt)


previous_impact_check = getattr(unreal, '_slime_impact_feedback_check', None)
assert previous_impact_check is None or previous_impact_check.closed
unreal._slime_impact_feedback_check = SlimeImpactFeedbackCheck()
