"""Configure the Fighter's melee magnetism, damage volume and dodge impulse."""
import unreal, json
from pathlib import Path

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
assert profile

# Melee magnetism: a fresh swing dashes the character to a standoff in front of the target inside
# this range. The lock-on range (2000 cm) is a targeting distance, not an attack reach.
MAGNET_RANGE = 300.0
MAGNET_HALF_ANGLE = 70.0
MAGNET_STOP_DISTANCE = 110.0
MAGNET_DASH_DURATION = 0.12
profile.set_editor_property('melee_magnet_range', MAGNET_RANGE)
profile.set_editor_property('melee_magnet_half_angle', MAGNET_HALF_ANGLE)
profile.set_editor_property('melee_magnet_stop_distance', MAGNET_STOP_DISTANCE)
profile.set_editor_property('melee_magnet_dash_duration', MAGNET_DASH_DURATION)

# Unarmed attacks need a forgiving damage volume: 70 cm along the arm and a 44 cm wide box, versus
# the 34 x 24 cm fist-sized box a first pass would use. The same box is swept on the off hand, so a
# left hook connects as well as a right one.
BLADE_LENGTH = 70.0
HIT_HALF_WIDTH = 22.0
profile.set_editor_property('blade_length', BLADE_LENGTH)
profile.set_editor_property('hit_half_width', HIT_HALF_WIDTH)
profile.set_editor_property('offhand_bone', 'hand_l')

# Dodge: the pack's step covers ~373 cm in 0.52 s of its clip. Playing the clip at 2.2x puts that
# step in ~0.24 s, so the impulse uses the Saber's snap timing (1600 cm/s over 0.18 s) with the
# Fighter's own distance: 1560 cm/s * 0.24 s = 374 cm.
dodge = profile.get_editor_property('dodge')
dodge.set_editor_property('play_rate', 2.2)
dodge.set_editor_property('duration', 0.24)
dodge.set_editor_property('speed', 1560.0)
dodge.set_editor_property('blend_in_time', 0.05)
profile.set_editor_property('dodge', dodge)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)

report = {
    'profile': profile.get_path_name(),
    'melee_magnet_range': profile.get_editor_property('melee_magnet_range'),
    'melee_magnet_half_angle': profile.get_editor_property('melee_magnet_half_angle'),
    'melee_magnet_stop_distance': profile.get_editor_property('melee_magnet_stop_distance'),
    'melee_magnet_dash_duration': profile.get_editor_property('melee_magnet_dash_duration'),
    'blade_length': profile.get_editor_property('blade_length'),
    'hit_half_width': profile.get_editor_property('hit_half_width'),
    'offhand_bone': str(profile.get_editor_property('offhand_bone')),
    'dodge_play_rate': dodge.get_editor_property('play_rate'),
    'dodge_duration': dodge.get_editor_property('duration'),
    'dodge_speed': dodge.get_editor_property('speed'),
    'dodge_travel_cm': round(dodge.get_editor_property('speed') * dodge.get_editor_property('duration'), 1),
    'status': 'complete',
}
Path(unreal.Paths.project_saved_dir(), 'FighterProfileTuning.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_PROFILE_TUNED')
