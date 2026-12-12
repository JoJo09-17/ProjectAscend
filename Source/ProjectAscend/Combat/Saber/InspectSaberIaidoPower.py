"""Read source Katana poses without editing assets; record timing and root travel."""
import json
from pathlib import Path
import unreal

base = '/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/'
sources = {
    'iaido': base + '02_Combo_Attack_02/AS_Combo_Attack_02_04_Seq',
    'power': base + '17_Power_Attack/AS_Power_Attack_Seq',
}
rows = []
for name, path in sources.items():
    seq = unreal.load_asset(path)
    assert isinstance(seq, unreal.AnimSequence), path
    model = seq.get_editor_property('data_model_interface')
    rate = model.get_frame_rate()
    frequency = rate.numerator / rate.denominator
    frames = []
    for i in range(model.get_number_of_keys()):
        t = min(i / frequency, seq.get_play_length())
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq, t, unreal.AnimPoseEvaluationOptions())
        bones = {}
        for bone in ('root', 'pelvis', 'hand_r', 'hand_l', 'foot_l', 'foot_r', 'Katana_weapon_01'):
            value = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
            bones[bone] = {'p': [value.translation.x, value.translation.y, value.translation.z],
                           'q': [value.rotation.x, value.rotation.y, value.rotation.z, value.rotation.w]}
            if bone == 'Katana_weapon_01':
                tip = unreal.MathLibrary.transform_location(value, unreal.Vector(0, 0, 100))
                bones['blade_tip'] = {'p': [tip.x, tip.y, tip.z]}
        frames.append({'t': t, 'bones': bones})
    rows.append({'name': name, 'source': path, 'length': seq.get_play_length(),
                 'sample_rate': frequency, 'source_keys': model.get_number_of_keys(),
                 'skeleton': seq.get_editor_property('skeleton').get_path_name(), 'frames': frames})
Path(unreal.Paths.project_saved_dir(), 'SaberIaidoPowerSource.json').write_text(json.dumps(rows, indent=2), encoding='utf-8')
print('SABER_IAIDO_POWER_SOURCES', [(r['name'], r['length']) for r in rows])
