"""Read-only Power foot IK diagnostics across data modes and exact/subframe times."""
import heapq
import json
import math
from pathlib import Path
import unreal

sequence = unreal.load_asset('/Game/Combat/Saber/Skills/Power/Manny/SaberPower_AS_Power_Attack_Seq')
assert sequence
length = sequence.get_play_length()
report = {'sequence': sequence.get_path_name(), 'length': length, 'properties': {}, 'modes': []}
for field in ('number_of_sampled_keys', 'sampling_frame_rate', 'platform_target_frame_rate', 'retarget_source',
              'retarget_source_asset', 'bone_compression_settings', 'curve_compression_settings',
              'compression_error_threshold_scale', 'allow_frame_stripping', 'enable_root_motion'):
    try:
        report['properties'][field] = str(sequence.get_editor_property(field))
    except Exception as exc:
        report['properties'][field] = str(exc)


def unpack(transform):
    return {'p': [transform.translation.x, transform.translation.y, transform.translation.z],
            'q': [getattr(transform.rotation, axis) for axis in ('x', 'y', 'z', 'w')]}


def error(a, b):
    dot = abs(sum(getattr(a.rotation, axis) * getattr(b.rotation, axis) for axis in ('x', 'y', 'z', 'w')))
    return (a.translation - b.translation).length(), math.degrees(2 * math.acos(min(1., dot)))


groups = {
    'key240': [min(length, index / 240.) for index in range(round(length * 240) + 1)],
    'mid240': [(index + .5) / 240. for index in range(round(length * 240))],
    'offset61': [min(length, index / 61. + .0037) for index in range(math.ceil(length * 61))],
}
for mode_name in ('RAW', 'COMPRESSED'):
    for retarget in (False, True):
        options = unreal.AnimPoseEvaluationOptions()
        options.set_editor_property('evaluation_type', getattr(unreal.AnimDataEvalType, mode_name))
        options.set_editor_property('should_retarget', retarget)
        options.set_editor_property('incorporate_root_motion_into_pose', True)
        row = {'evaluation': mode_name, 'retarget': retarget, 'groups': {}}
        for group, times in groups.items():
            peaks = []
            max_angle = 0.
            for index, time in enumerate(times):
                pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, time, options)
                for side in ('l', 'r'):
                    foot = unreal.AnimPoseExtensions.get_bone_pose(pose, 'foot_' + side, unreal.AnimPoseSpaces.WORLD)
                    ik = unreal.AnimPoseExtensions.get_bone_pose(pose, 'ik_foot_' + side, unreal.AnimPoseSpaces.WORLD)
                    distance, angle = error(foot, ik)
                    max_angle = max(max_angle, angle)
                    if len(peaks) < 8 or distance > peaks[0][0]:
                        entry = {'time': time, 'side': side, 'distance': distance, 'angle': angle,
                                 'transforms': {}}
                        for bone in ('root', 'pelvis', 'ik_foot_root', 'foot_' + side, 'ik_foot_' + side):
                            entry['transforms'][bone] = {
                                'world': unpack(unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)),
                                'local': unpack(unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL))}
                        item = (distance, index * 2 + int(side == 'r'), entry)
                        if len(peaks) < 8:
                            heapq.heappush(peaks, item)
                        else:
                            heapq.heapreplace(peaks, item)
            row['groups'][group] = {'max_angle': max_angle, 'peaks': [entry for _, _, entry in sorted(peaks, reverse=True)]}
        report['modes'].append(row)
        print('POWER_IK_DIAGNOSTIC_MODE', mode_name, retarget,
              {name: (value['peaks'][0]['distance'], value['max_angle'], value['peaks'][0]['time'])
               for name, value in row['groups'].items()})

Path(unreal.Paths.project_saved_dir(), 'SaberPowerFootIKInspection.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('POWER_FOOT_IK_INSPECTION_COMPLETE')
