"""Compare old and new Saber combo root and pelvis displacement."""
import json
from pathlib import Path
import unreal

base = '/Game/Combat/Melee/Manny'
sets = {
    'old_light': (base + '/SwordAttack01/Manny_Saber_Combo_Attack_01_{:02d}_Seq', 'root'),
    'old_heavy': (base + '/SwordAttack02/Manny_Saber_Combo_Attack_02_{:02d}_Seq', 'root'),
    'new_light': (base + '/KatanaV02/Manny_Saber_AS_Combo_Attack_02_{:02d}_V02_Seq', 'root'),
    'new_heavy': (base + '/KatanaV02/Manny_Saber_AS_Combo_Attack_05_{:02d}_V02_Seq', 'root'),
    'source_light': ('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/02_Combo_Attack_02/AS_Combo_Attack_02_{:02d}_V02_Seq', 'pelvis'),
    'source_heavy': ('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/05_Combo_Attack_05/AS_Combo_Attack_05_{:02d}_V02_Seq', 'pelvis'),
    'source_light_root': ('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/02_Combo_Attack_02/AS_Combo_Attack_02_{:02d}_V02_Seq', 'root'),
    'source_heavy_root': ('/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/05_Combo_Attack_05/AS_Combo_Attack_05_{:02d}_V02_Seq', 'root'),
}
report = {}
for label, (pattern, bone) in sets.items():
    rows = []
    for i in range(1, 5):
        sequence = unreal.load_asset(pattern.format(i))
        assert sequence, pattern.format(i)
        length = sequence.get_play_length()
        poses = [unreal.AnimationLibrary.get_bone_pose_for_time(sequence, bone, length * fraction, False).translation
                 for fraction in (0, .25, .5, .75, .99)]
        origin = poses[0]
        rows.append({'stage': i, 'length': round(length, 3),
                     'offsets': [[round(v, 2) for v in (point.x-origin.x, point.y-origin.y, point.z-origin.z)]
                                 for point in poses]})
    report[label] = rows
Path(unreal.Paths.project_saved_dir(), 'KatanaRootTravel.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_ROOT_TRAVEL_INSPECTED')
