"""Create editable Enhanced Input assets; preserve existing keyboard mappings.

GAMEPAD_OWNERS is the single source of truth for gamepad keys: every action owns exactly
the keys listed there, and a physical key can never drive two actions.
"""
import unreal

tools = unreal.AssetToolsHelpers.get_asset_tools()
context = unreal.load_asset('/Game/Input/IMC_Default')
assert context
data = context.get_editor_property('default_key_mappings')
mappings = list(data.get_editor_property('mappings'))

# Keyboard and mouse keys live outside the gamepad table.
POINTER_SPECS = [
    ('IA_LightAttack', 'LeftMouseButton'),
    ('IA_HeavyAttack', 'RightMouseButton'),
]
# Stick actions are the only axis-2D inputs.
STICK_ACTIONS = {'IA_GamepadMove', 'IA_GamepadSwitchTarget'}

GAMEPAD_OWNERS = {
    'IA_GamepadMove': ('Gamepad_Left2D',),
    'IA_GamepadSwitchTarget': ('Gamepad_Right2D',),
    # Light attack sits on X with LB kept as a secondary button.
    'IA_GamepadLightAttack': ('Gamepad_FaceButton_Left', 'Gamepad_LeftShoulder'),
    'IA_GamepadHeavyAttack': ('Gamepad_FaceButton_Top',),
    'IA_GamepadDodge': ('Gamepad_FaceButton_Right',),
    'IA_GamepadSkill1': ('Gamepad_RightShoulder',),
    # Skill2 is intentionally unbound for now: the triggers drive absorb (LT) and skill3 (RT).
    'IA_GamepadSkill2': (),
    'IA_GamepadSkill3': ('Gamepad_RightTriggerAxis',),
    # Hold LT to pull in nearby elemental energy orbs.
    'IA_GamepadAbsorbEnergy': ('Gamepad_LeftTriggerAxis',),
    'IA_Jump': ('Gamepad_FaceButton_Bottom',),
}


def load_or_create(name, axis2d):
    action = unreal.load_asset('/Game/Input/Actions/' + name)
    if action:
        return action
    action = tools.create_asset(name, '/Game/Input/Actions', unreal.InputAction, unreal.InputAction_Factory())
    action.set_editor_property('value_type',
                               unreal.InputActionValueType.AXIS2D if axis2d else unreal.InputActionValueType.BOOLEAN)
    if axis2d:
        action.set_editor_property('modifiers', [unreal.new_object(unreal.InputModifierDeadZone, outer=action)])
    unreal.EditorAssetLibrary.save_loaded_asset(action)
    return action


def configure_action(action, keys):
    """Trigger axes need a down threshold; face buttons must stay plain boolean."""
    if action.get_name() in STICK_ACTIONS:
        return
    if any(key.endswith('Axis') for key in keys):
        if action.get_editor_property('value_type') != unreal.InputActionValueType.AXIS1D:
            action.set_editor_property('value_type', unreal.InputActionValueType.AXIS1D)
        if not action.get_editor_property('triggers'):
            action.set_editor_property('triggers', [unreal.new_object(unreal.InputTriggerDown, outer=action)])
    else:
        action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)
        if action.get_editor_property('triggers'):
            action.set_editor_property('triggers', [])
    unreal.EditorAssetLibrary.save_loaded_asset(action)


def key_name(mapping):
    return str(mapping.get_editor_property('key').get_editor_property('key_name'))


owned_keys = {key for keys in GAMEPAD_OWNERS.values() for key in keys}
# Drop a gamepad mapping when its action does not own that key, or when another action does.
mappings = [m for m in mappings if not (
    key_name(m).startswith('Gamepad_') and m.get_editor_property('action') and
    key_name(m) not in GAMEPAD_OWNERS.get(m.get_editor_property('action').get_name(), ())
)]
mappings = [m for m in mappings if not (
    key_name(m) in owned_keys and m.get_editor_property('action') and
    key_name(m) not in GAMEPAD_OWNERS.get(m.get_editor_property('action').get_name(), ())
)]

for name, keys in GAMEPAD_OWNERS.items():
    action = load_or_create(name, name in STICK_ACTIONS)
    configure_action(action, keys)
    for key in keys:
        if not any(m.get_editor_property('action') == action and key_name(m) == key for m in mappings):
            entry = unreal.EnhancedActionKeyMapping()
            entry.set_editor_property('action', action)
            input_key = unreal.Key()
            input_key.set_editor_property('key_name', key)
            entry.set_editor_property('key', input_key)
            mappings.append(entry)

for name, key in POINTER_SPECS:
    action = load_or_create(name, False)
    configure_action(action, (key,))
    if not any(m.get_editor_property('action') == action and key_name(m) == key for m in mappings):
        entry = unreal.EnhancedActionKeyMapping()
        entry.set_editor_property('action', action)
        input_key = unreal.Key()
        input_key.set_editor_property('key_name', key)
        entry.set_editor_property('key', input_key)
        mappings.append(entry)

# The old click-to-move action must not also consume the attack mouse button.
mappings = [m for m in mappings if not (
    m.get_editor_property('action') and
    m.get_editor_property('action').get_name() == 'IA_SetDestination_Click' and
    key_name(m) == 'LeftMouseButton')]

data.set_editor_property('mappings', mappings)
context.set_editor_property('default_key_mappings', data)
assert unreal.EditorAssetLibrary.save_loaded_asset(context, only_if_is_dirty=False)
for m in mappings:
    unreal.log('COMBAT_MAPPING ' + m.get_editor_property('action').get_name() + ' ' + key_name(m))
unreal.log('COMBAT_INPUT_ASSETS_SAVED')
