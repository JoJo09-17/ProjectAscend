"""Compare the shipped light montages with the new heavy montages property by property."""
import unreal, json
from pathlib import Path

root = '/Game/Combat/Melee/Montages'
names = ['AM_Manny_Saber_Combo_01_01', 'AM_Manny_Saber_Combo_01_02',
         'AM_Manny_Saber_Heavy_02_01', 'AM_Manny_Saber_Heavy_02_02', 'AM_Manny_Sword_Heavy']
report = {}
for name in names:
    montage = unreal.load_asset(f'{root}/{name}')
    if not montage:
        report[name] = None
        continue
    info = {'length': round(montage.get_play_length(), 3)}
    for prop in ('enable_auto_blend_out', 'enable_root_motion', 'rate_scale', 'sync_group',
                 'blend_mode_in', 'blend_mode_out', 'preview_base_pose_type',
                 'b_enable_root_motion_translation', 'b_enable_root_motion_rotation'):
        try:
            info[prop] = str(montage.get_editor_property(prop))
        except Exception as error:
            info[prop] = f'<{type(error).__name__}>'
    for prop in ('blend_in', 'blend_out'):
        try:
            blend = montage.get_editor_property(prop)
            info[prop] = {'time': round(blend.get_editor_property('blend_time'), 3),
                          'option': str(blend.get_editor_property('blend_option'))}
        except Exception as error:
            info[prop] = f'<{type(error).__name__}>'
    try:
        tracks = montage.get_editor_property('slot_anim_tracks')
        info['slot_tracks'] = [{'slot': str(t.get_editor_property('slot_name')),
                                'anims': len(t.get_editor_property('anim_track').get_editor_property('anim_segments'))}
                               for t in tracks]
    except Exception as error:
        info['slot_tracks'] = f'<{type(error).__name__}: {error}>'
    try:
        info['notifies'] = [{'class': n.get_editor_property('notify_state_class').get_name() if n.get_editor_property('notify_state_class') else n.get_editor_property('notify_name'),
                             'time': round(n.get_editor_property('trigger_time_offset') + n.get_editor_property('display_time'), 3),
                             'duration': round(n.get_editor_property('duration'), 3)}
                            for n in montage.get_editor_property('notifies')]
    except Exception as error:
        info['notifies'] = f'<{type(error).__name__}>'
    report[name] = info

Path(unreal.Paths.project_saved_dir(), 'MontageComparison.json').write_text(json.dumps(report, indent=2))
unreal.log('MONTAGE_COMPARISON_DONE')
