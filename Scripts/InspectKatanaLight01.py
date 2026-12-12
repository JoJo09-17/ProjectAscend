"""Read-only timing and root travel for the requested Katana light combo."""
import json
from pathlib import Path
import unreal

root = '/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/01_Combo_Attack_01'
rows = []
for index in range(1, 5):
    sequence = unreal.load_asset(f'{root}/AS_Combo_Attack_01_{index:02d}_V02_Seq')
    assert sequence
    start = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'root', 0, False).translation
    end = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'root', sequence.get_play_length() * .99, False).translation
    delta = end - start
    rows.append({'source': sequence.get_path_name(), 'length': sequence.get_play_length(),
                 'skeleton': sequence.get_editor_property('skeleton').get_path_name(),
                 'root_delta': [delta.x, delta.y, delta.z]})
Path(unreal.Paths.project_saved_dir(), 'KatanaLight01Inspection.json').write_text(
    json.dumps(rows, indent=2), encoding='utf-8')
unreal.log('KATANA_LIGHT01_INSPECTED')
