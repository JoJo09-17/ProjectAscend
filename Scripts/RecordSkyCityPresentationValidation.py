"""Record completed validation; run only after reviewing the captured scene and UI."""
import datetime
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
saved = root / 'Saved'
native = (saved / 'Logs/SkyCityPresentation_Regression.log').read_text(errors='replace')
assert 'exit=0 60 test(s) reported' in native and 'Result={Fail}' not in native
assert 'Result: Succeeded' in (saved / 'Logs/SkyCityPresentation_Build.log').read_text(errors='replace')
scene = json.loads((saved / 'SkyCityPresentationPIE.json').read_text(encoding='utf-8'))
flow = json.loads((saved / 'EmberRunFlowPIE.json').read_text(encoding='utf-8'))
content = json.loads((saved / 'SkyCityPresentationFinalContent.json').read_text(encoding='utf-8'))
platform = json.loads((saved / 'TravelPlatformVisualPIE.json').read_text(encoding='utf-8'))
assert scene['status'] == flow['status'] == content['status'] == 'passed'
assert platform['status'] == 'passed'
assert len(scene['elements']) == 5 and all(r['passed'] for r in scene['elements'])
assert scene['sealed_platform_rules'] and scene['travel_reset_clears_inventory_and_sources']
assert {r['key'] for r in scene['actual_portal_key_arbitration']} == {'E', 'Gamepad_FaceButton_Bottom'}
assert all(r['no_attack'] and r['mana_unchanged'] and r['move_input_restored'] for r in scene['actual_portal_key_arbitration'])
assert len(flow['cases']) == 9 and all(r['passed'] for r in flow['cases'])
assert flow['run_id'] > scene['run_id'], 'Rerun UI flow on the final presentation build'
assert not flow['new_dirty_packages'] and not content['dirty_packages']
assert content['total_upgrades'] == 75 and content['slime_particles'] == 128
for path in [*scene['screenshots'].values(), *flow['screenshots'].values(), *platform['screenshots'].values()]:
    assert Path(path).is_file() and Path(path).stat().st_size > 0
scene['visual_review'] = 'reviewed_by_codex: authored rocks, water/air ribbons, electric arcs, platform states, navigation and adjacent-room map'
for name in ('SkyCityPresentationPIE.json', 'SceneElementBuildsPIE.json'):
    (saved / name).write_text(json.dumps(scene, ensure_ascii=False, indent=2), encoding='utf-8')
report = dict(status='passed', recorded_at=datetime.datetime.now().astimezone().isoformat(),
              native_tests=60, flow_cases=9, scene_elements=5, total_upgrades=75,
              scene_run_id=scene['run_id'], flow_run_id=flow['run_id'],
              platform_visual_run_id=platform['run_id'],
              final_change_after_flow='Edge navigation positions only; final scene preview rechecked',
              content_report='SkyCityPresentationFinalContent.json',
              native_log='Logs/SkyCityPresentation_Regression.log', visual_review='reviewed_by_codex',
              physical_gamepad_tested=False, editor_ready_map='StarterMap',
              fixtures='Fixed seed, repositioned actors, suspended AI; Enemy.Die only for room/result flow; actual Slate E/A and Enhanced Input')
(saved / 'SkyCityPresentationValidation.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps(report, ensure_ascii=False))
