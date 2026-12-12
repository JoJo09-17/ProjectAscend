import json
from pathlib import Path
import unreal

rows = []
for path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny', '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    profile = unreal.load_asset(path)
    for attack in list(profile.light_attacks) + list(profile.heavy_attacks):
        montage = attack.montage
        dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(montage.get_outer().get_path_name(), unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
        sequences = [unreal.load_asset(str(d)) for d in dependencies]
        sequences = [s for s in sequences if isinstance(s, unreal.AnimSequence)]
        assert len(sequences) == 1, (montage.get_path_name(), sequences)
        sequence = sequences[0]
        row = {'montage': montage.get_path_name(), 'sequence': sequence.get_path_name(), 'samples': []}
        for fraction in (0, .2, .4, .6, .8, 1):
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, sequence.get_play_length() * fraction, unreal.AnimPoseEvaluationOptions())
            sample = {'fraction': fraction, 'bones': {}}
            for bone in ('hand_r', 'hand_l', 'ik_hand_r', 'ik_hand_l', 'ik_hand_gun', 'ik_hand_root', 'foot_r', 'ik_foot_r', 'foot_l', 'ik_foot_l'):
                t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
                sample['bones'][bone] = {'p': [t.translation.x, t.translation.y, t.translation.z], 'q': [t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w]}
            row['samples'].append(sample)
        rows.append(row)
report = {'animations': rows, 'niagara': {}}
for name in ('NS_Katana_LightAttack_001', 'NS_Katana_Trail'):
    system = unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/' + name)
    report['niagara'][name] = list(unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system))
Path(unreal.Paths.project_saved_dir(), 'KatanaRibbonIKDiagnosis.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('KATANA_IK_DIAGNOSIS_SAVED', len(rows))
