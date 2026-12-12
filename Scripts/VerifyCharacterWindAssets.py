"""Validate the saved character wind DA, player binding and two motor examples."""
import unreal

root = '/Game/Combat/Wind/'
output = unreal.load_asset(root + 'DA_PlayerWindOutput')
slash = unreal.load_asset(root + 'DA_WindSaberSlash')
heavy = unreal.load_asset(root + 'DA_WindSaberHeavyBurst')
assert isinstance(output, unreal.AscendCharacterWindProfile)
assert isinstance(slash, unreal.AscendWindMotorProfile)
assert isinstance(heavy, unreal.AscendWindMotorProfile)
assert output.get_editor_property('default_motor').get_name() == 'DA_CharacterMotionResponse'
assert len(output.get_editor_property('motion_sources')) == 1
assert sum(s.get_editor_property('use_weapon_transform') for s in output.get_editor_property('motion_sources')) == 0
assert output.get_editor_property('strength_scale') > 0
assert slash.get_editor_property('motor_type') == unreal.AscendWindMotorType.DIRECTIONAL
assert heavy.get_editor_property('motor_type') == unreal.AscendWindMotorType.DIRECTIONAL
assert slash.get_editor_property('motion_response') > 0
assert heavy.get_editor_property('motion_response') > 0

bp = unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
assert bp
player = unreal.get_default_object(bp.generated_class())
wind = player.get_component_by_class(unreal.AscendCharacterWindComponent)
assert wind and wind.get_editor_property('profile') == output

saber = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert saber
for chain, expected_motor in (('light_attacks', slash), ('heavy_attacks', heavy)):
    attacks = saber.get_editor_property(chain)
    assert len(attacks) == 4, chain
    for attack in attacks:
        montage = attack.get_editor_property('montage')
        assert montage, chain
        states = [event.get_editor_property('notify_state_class')
                  for event in unreal.AnimationLibrary.get_animation_notify_events(montage)]
        wind_states = [state for state in states if isinstance(state, unreal.AscendWindOutputNotifyState)]
        assert len(wind_states) == 1, (montage.get_name(), len(wind_states))
        assert wind_states[0].get_editor_property('motor_profile') == expected_motor
        print('CHARACTER_WIND_NOTIFY_OK', montage.get_name(), expected_motor.get_name())

print('CHARACTER_WIND_ASSETS_VERIFIED')
