"""Read-only dump of the Fighter profile's combat tuning values as loaded from disk."""
import unreal

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
dodge = profile.get_editor_property('dodge')
fields = [
    ('style', profile.get_editor_property('combat_style')),
    ('melee_magnet_range', profile.get_editor_property('melee_magnet_range')),
    ('melee_magnet_half_angle', profile.get_editor_property('melee_magnet_half_angle')),
    ('melee_magnet_stop_distance', profile.get_editor_property('melee_magnet_stop_distance')),
    ('melee_magnet_dash_duration', profile.get_editor_property('melee_magnet_dash_duration')),
    ('weapon_bone', profile.get_editor_property('weapon_bone')),
    ('offhand_bone', profile.get_editor_property('offhand_bone')),
    ('weapon_offset', profile.get_editor_property('weapon_offset')),
    ('blade_length', profile.get_editor_property('blade_length')),
    ('hit_half_width', profile.get_editor_property('hit_half_width')),
    ('dodge_play_rate', dodge.get_editor_property('play_rate')),
    ('dodge_duration', dodge.get_editor_property('duration')),
    ('dodge_speed', dodge.get_editor_property('speed')),
    ('dodge_travel_cm', dodge.get_editor_property('speed') * dodge.get_editor_property('duration')),
    ('light_stages', len(profile.get_editor_property('light_attacks'))),
    ('heavy_stages', len(profile.get_editor_property('heavy_attacks'))),
]
for name, value in fields:
    print('{}={}'.format(name, value))
