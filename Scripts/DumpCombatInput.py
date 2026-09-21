"""Dump every persisted combat mapping and attack action configuration."""
import unreal, json
from pathlib import Path

context = unreal.load_asset('/Game/Input/IMC_Default')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
report = {'mappings': [], 'actions': {}}
for m in mappings:
    action = m.get_editor_property('action')
    report['mappings'].append({
        'action': action.get_name() if action else None,
        'key': str(m.get_editor_property('key').get_editor_property('key_name')),
    })
report['mappings'].sort(key=lambda r: (r['action'] or '', r['key']))

for name in ('IA_LightAttack', 'IA_HeavyAttack', 'IA_GamepadLightAttack', 'IA_GamepadHeavyAttack',
             'IA_GamepadDodge', 'IA_GamepadSkill1', 'IA_GamepadSkill2', 'IA_GamepadSkill3', 'IA_Jump',
             'IA_AbilitySlot_1', 'IA_AbilitySlot_2', 'IA_AbilitySlot_3', 'IA_Move'):
    action = unreal.load_asset('/Game/Input/Actions/' + name)
    if not action:
        report['actions'][name] = None
        continue
    report['actions'][name] = {
        'value_type': str(action.get_editor_property('value_type')),
        'triggers': [t.get_class().get_name() for t in action.get_editor_property('triggers')],
        'modifiers': [t.get_class().get_name() for t in action.get_editor_property('modifiers')],
        'keys': [str(m['key']) for m in report['mappings'] if m['action'] == name],
    }

# Which action a physical gamepad key drives, so an exclusivity break is visible.
report['gamepad_key_owners'] = {}
for m in report['mappings']:
    if m['key'].startswith('Gamepad_'):
        report['gamepad_key_owners'].setdefault(m['key'], []).append(m['action'])

Path(unreal.Paths.project_saved_dir(), 'CombatInputDump.json').write_text(json.dumps(report, indent=2))
unreal.log('COMBAT_INPUT_DUMP_DONE')
