"""Build the four button-gated Combo04 follow-ups for both playable Saber skeletons.

Run in the project editor. Attack parameters remain editable on the profile,
and hit/transition timing remains authored on each montage.
"""
import json
from pathlib import Path
import unreal

ASSET = unreal.EditorAssetLibrary
LIB = unreal.AscendMeleeEditorLibrary
ROOT = '/Game/Combat/Melee'
SOURCE = '/Game/ArtAsset/Animations/Katana_Animations'
HELL = '/Game/ArtAsset/Character/HellGirl/Gameplay'
MANNY = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
SOURCE_MESH = unreal.load_asset(SOURCE + '/Demo/Mannequins/Meshes/SKM_Manny_Simple')
report = []


def retarget(source, source_mesh, target_mesh, rig_path, destination, prefix):
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [ASSET.find_asset_data(source.get_path_name())], source_mesh, target_mesh,
            unreal.load_asset(rig_path), prefix=prefix, include_referenced_assets=False,
            overwrite_existing_files=False)
        assert len(results) == 1
        sequence = results[0].get_asset()
        assert ASSET.rename_asset(sequence.get_path_name(), destination)
        if source_mesh == SOURCE_MESH:
            assert LIB.bake_pelvis_root_motion(sequence)
        else:
            assert LIB.restore_authored_root_motion(sequence, source)
        assert LIB.refine_fighter_skill_foot_ik(sequence, 240)
        assert LIB.sync_hand_ik_tracks(sequence)
    sequence.set_editor_property('enable_root_motion', True)
    sequence.set_editor_property('force_root_lock', True)
    assert sequence.get_editor_property('skeleton') == target_mesh.get_editor_property('skeleton')
    assert ASSET.save_loaded_asset(sequence, False)
    return sequence


for index in range(1, 5):
    original = unreal.load_asset(f'{SOURCE}/Animations/Sequence2/02_Attack/01_Version_01/'
                                f'04_Combo_Attack_04/AS_Combo_Attack_04_{index:02d}_Seq')
    assert original
    manny = retarget(original, SOURCE_MESH, MANNY, ROOT + '/Rigs/RTG_Katana_Manny',
                     f'{ROOT}/Manny/KatanaCombo04/Manny_Saber_{original.get_name()}', 'Manny_Saber_')
    hell_mesh = unreal.load_asset(HELL + '/Mesh/SK_HellGirl_Saber')
    hell = retarget(manny, MANNY, hell_mesh, HELL + '/Rigs/RTG_Manny_HellGirl',
                    f'{HELL}/Animations/HellGirl_{manny.get_name()}', 'HellGirl_')
    for label, sequence, profile_path, folder, prefix in (
        ('Manny', manny, ROOT + '/Profiles/DA_Saber_Manny', ROOT + '/Montages', ''),
        ('HellGirl', hell, HELL + '/Configuration/DA_Saber_HellGirl', HELL + '/Animations', 'HellGirl_')):
        name = f'{prefix}AM_Manny_Saber_LightFourthHeavy_04_{index:02d}'
        montage = unreal.load_asset(f'{folder}/{name}')
        if not montage:
            factory = unreal.AnimMontageFactory()
            factory.set_editor_property('source_animation', sequence)
            factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
            montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.AnimMontage, factory)
        assert montage and LIB.set_montage_slot(montage, 'MeleeSlot')
        assert LIB.configure_smooth_montage(montage, .10, .18)
        assert ASSET.save_loaded_asset(montage, False)
        row = dict(role=label, stage=index, source=original.get_path_name(), sequence=sequence.get_path_name(),
                   montage=montage.get_path_name(), profile=profile_path, length=sequence.get_play_length())
        # Blade velocity is sampled in component space, including the actual weapon attachment.
        profile = unreal.load_asset(profile_path)
        offset = profile.weapon_attachments[0].offset
        options = unreal.AnimPoseEvaluationOptions()
        previous = None
        curve = []
        for frame in range(round(sequence.get_play_length()*60)+1):
            t = frame/60
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, t, options)
            hand = unreal.AnimPoseExtensions.get_bone_pose(pose, 'hand_r', unreal.AnimPoseSpaces.WORLD)
            tip = hand.transform_location(offset.transform_location(unreal.Vector(0, 0, 100)))
            if previous is not None:
                curve.append([round(t,4), round((tip-previous).length()*60,2)])
            previous = tip
        row['blade_speed_cm_s'] = curve
        report.append(row)
        print('COMBO04_PREPARED', label, index, row['length'], 'PEAK', max(curve, key=lambda x:x[1]), 'CURVE', curve[::6])

Path(unreal.Paths.project_saved_dir(), 'SaberLightFourthHeavyPrepared.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
