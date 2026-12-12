"""Read back persisted Enhanced Input assets without modifying them."""
import unreal

context = unreal.load_asset('/Game/Input/IMC_Default')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
expected = [
    ('IA_LightAttack', 'LeftMouseButton'), ('IA_HeavyAttack', 'RightMouseButton'),
    ('IA_GamepadMove', 'Gamepad_Left2D'), ('IA_GamepadSwitchTarget', 'Gamepad_Right2D'),
    ('IA_GamepadLightAttack', 'Gamepad_FaceButton_Left'),
    ('IA_GamepadSkill2', 'Gamepad_LeftShoulder'),
    ('IA_GamepadHeavyAttack', 'Gamepad_FaceButton_Top'),
    ('IA_GamepadDodge', 'Gamepad_FaceButton_Right'),
    ('IA_GamepadSkill1', 'Gamepad_RightShoulder'),
    ('IA_GamepadSkill3', 'Gamepad_RightTriggerAxis'),
    ('IA_GamepadAbsorbEnergy', 'Gamepad_LeftTriggerAxis'),
    ('IA_Jump', 'SpaceBar'),
    ('IA_Jump', 'Gamepad_FaceButton_Bottom'),
]
for name, key in expected:
    matches = [m for m in mappings if (
        m.get_editor_property('action').get_name() == name and
        str(m.get_editor_property('key').get_editor_property('key_name')) == key
    )]
    assert len(matches) == 1, name
    action = matches[0].get_editor_property('action')
    if name in ('IA_GamepadMove', 'IA_GamepadSwitchTarget'):
        assert action.get_editor_property('value_type') == unreal.InputActionValueType.AXIS2D
        assert len(action.get_editor_property('modifiers')) == 1
    if name in ('IA_GamepadLightAttack', 'IA_GamepadSkill1', 'IA_GamepadSkill2'):
        # X, RB and LB are plain face/shoulder buttons.
        assert action.get_editor_property('value_type') == unreal.InputActionValueType.BOOLEAN, name
        assert not action.get_editor_property('triggers'), name
    if name == 'IA_GamepadHeavyAttack':
        assert action.get_editor_property('value_type') == unreal.InputActionValueType.BOOLEAN, name
        assert not action.get_editor_property('triggers'), name
    if name == 'IA_GamepadAbsorbEnergy':
        # Holding the trigger absorbs: the axis acts as a press/release pair.
        assert action.get_editor_property('value_type') == unreal.InputActionValueType.AXIS1D, name
        assert len(action.get_editor_property('triggers')) == 1, name
    if name == 'IA_GamepadSkill3':
        # Skill3 moved to the other trigger and keeps the same press semantics.
        assert action.get_editor_property('value_type') == unreal.InputActionValueType.AXIS1D, name
        assert len(action.get_editor_property('triggers')) == 1, name
    unreal.log('INPUT_VERIFIED ' + name + ' = ' + key)
assert not any(
    m.get_editor_property('action').get_name() != 'IA_Jump' and
    str(m.get_editor_property('key').get_editor_property('key_name')) == 'Gamepad_FaceButton_Bottom'
    for m in mappings
)
# One physical gamepad key must never drive two actions.
seen = {}
for m in mappings:
    key = str(m.get_editor_property('key').get_editor_property('key_name'))
    if not key.startswith('Gamepad_'):
        continue
    name = m.get_editor_property('action').get_name()
    assert key not in seen or seen[key] == name, 'duplicate gamepad key ' + key
    seen[key] = name
assert seen['Gamepad_FaceButton_Left'] == 'IA_GamepadLightAttack', seen
assert seen['Gamepad_LeftShoulder'] == 'IA_GamepadSkill2', seen
assert seen['Gamepad_FaceButton_Top'] == 'IA_GamepadHeavyAttack', seen
assert seen['Gamepad_RightShoulder'] == 'IA_GamepadSkill1', seen
assert seen['Gamepad_LeftTriggerAxis'] == 'IA_GamepadAbsorbEnergy', seen
assert seen['Gamepad_RightTriggerAxis'] == 'IA_GamepadSkill3', seen
unreal.log('COMBAT_INPUT_VERIFIED: attack buttons X/Y, skills RB/LB/RT, LT absorbs energy, gamepad keys exclusive')
