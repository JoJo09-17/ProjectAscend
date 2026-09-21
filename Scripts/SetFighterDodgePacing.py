"""Derive the Fighter dodge displacement from the pack's own root-bone travel curve."""
import unreal, json
from pathlib import Path

SRC = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence/05_Dodge/01_Dodge'
NAMES = ['Dodge_Front_Seq', 'Dodge_Front_R_45_Seq', 'Dodge_R_Seq', 'Dodge_Back_R_45_Seq',
         'Dodge_Back_Seq', 'Dodge_Back_L_45_Seq', 'Dodge_L_Seq', 'Dodge_Front_L_45_Seq']
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
assert profile
report = {'clips': []}
totals, active_times = [], []
for name in NAMES:
    asset = unreal.load_asset(f'{SRC}/{name}')
    assert asset, name
    length = asset.get_play_length()
    start = unreal.AnimationLibrary.get_bone_pose_for_time(asset, 'root', 0.0, False).translation
    curve = []
    for step in range(41):
        t = length * step / 40
        pose = unreal.AnimationLibrary.get_bone_pose_for_time(asset, 'root', t, False).translation
        curve.append((t, ((pose.x - start.x) ** 2 + (pose.y - start.y) ** 2) ** .5))
    total = curve[-1][1]
    # The dodge's step is over once it has covered most of its travel; the rest is recovery.
    active = next((t for t, d in curve if d >= total * .9), length)
    totals.append(total)
    active_times.append(active)
    report['clips'].append({'name': name, 'authored_travel_cm': round(total, 1),
                            'active_seconds': round(active, 3), 'length': round(length, 3)})

average_travel = sum(totals) / len(totals)
average_active = sum(active_times) / len(active_times)
# Keep a floor so a very front-loaded clip cannot ask for an unusable impulse.
duration = max(round(average_active, 2), .25)
speed = round(average_travel / duration / 10) * 10
report.update({'average_travel_cm': round(average_travel, 1), 'average_active_seconds': round(average_active, 3),
               'chosen_duration': duration, 'chosen_speed': speed, 'expected_travel_cm': round(speed * duration, 1)})

dodge = profile.get_editor_property('dodge')
dodge.set_editor_property('duration', duration)
dodge.set_editor_property('speed', speed)
dodge.set_editor_property('play_rate', 1.0)
profile.set_editor_property('dodge', dodge)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)
report['status'] = 'complete'
Path(unreal.Paths.project_saved_dir(), 'FighterDodgePacing.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_DODGE_PACING_SET')
