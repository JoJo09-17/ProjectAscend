"""Read current Saber/Fighter timing without changing assets."""
import unreal, json
from pathlib import Path

report = {}
for style in ['Saber', 'Fighter']:
    profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_'+style+'_Manny')
    rows = []
    for field in ['light_attacks', 'heavy_attacks']:
        for attack in profile.get_editor_property(field):
            montage = attack.get_editor_property('montage')
            rows.append({'chain':field, 'montage':montage.get_path_name(), 'length':montage.get_play_length(),
                'play_rate':attack.get_editor_property('play_rate'),
                'transition':attack.get_editor_property('combo_transition_time'),
                'blend_in':montage.get_editor_property('blend_in').get_editor_property('blend_time'),
                'blend_out':montage.get_editor_property('blend_out').get_editor_property('blend_time')})
    report[style]={'buffer':profile.get_editor_property('melee_input_buffer_duration'),
                   'reset':profile.get_editor_property('melee_combo_reset_delay'), 'stages':rows}
Path(unreal.Paths.project_saved_dir(),'MeleeComboInputBefore.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report))
