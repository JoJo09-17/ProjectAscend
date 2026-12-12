"""Retarget Katana V02 combos onto Manny and configure Saber light/heavy montages.

The existing profile remains authoritative for damage, play rate, the heavy
finisher blink, and mixed-combo behaviour. Existing montage timings are copied.
"""
import json
from pathlib import Path

import unreal

LIB = unreal.AscendMeleeEditorLibrary
ASSET = unreal.EditorAssetLibrary
ROOT = '/Game/Combat/Melee'
SOURCE_ROOT = '/Game/ArtAsset/Animations/Katana_Animations'
SOURCE_MESH = unreal.load_asset(SOURCE_ROOT + '/Demo/Mannequins/Meshes/SKM_Manny_Simple')
TARGET_MESH = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
PROFILE = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
assert SOURCE_MESH and TARGET_MESH and PROFILE


def asset(path):
    result = unreal.load_asset(path)
    assert result, path
    return result


def setup_retargeter():
    rig_path = ROOT + '/Rigs/IKR_KatanaSource'
    rig = unreal.load_asset(rig_path) or ASSET.duplicate_asset(ROOT + '/Rigs/IKR_SwordSource', rig_path)
    assert rig
    assert unreal.IKRigController.get_controller(rig).set_skeletal_mesh(SOURCE_MESH)
    assert ASSET.save_loaded_asset(rig, only_if_is_dirty=False)

    path = ROOT + '/Rigs/RTG_Katana_Manny'
    retargeter = unreal.load_asset(path) or ASSET.duplicate_asset(ROOT + '/Rigs/RTG_Sword_Manny', path)
    assert retargeter
    controller = unreal.IKRetargeterController.get_controller(retargeter)
    for side, ik_rig in ((unreal.RetargetSourceOrTarget.SOURCE, rig),
                         (unreal.RetargetSourceOrTarget.TARGET, asset(ROOT + '/Rigs/IKR_Manny'))):
        controller.set_ik_rig(side, ik_rig)
        controller.assign_ik_rig_to_all_ops(side, ik_rig)
        controller.reset_retarget_pose('Default Pose', [], side)
    controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    assert ASSET.save_loaded_asset(retargeter, only_if_is_dirty=False)
    return retargeter


CHAINS = [
    ('light_attacks', '01_Combo_Attack_01', 'AS_Combo_Attack_01', 'AM_Manny_Saber_Combo_01', 'AM_Manny_Saber_KatanaV02_Light01'),
    ('heavy_attacks', '05_Combo_Attack_05', 'AS_Combo_Attack_05', 'AM_Manny_Saber_Heavy_02', 'AM_Manny_Saber_KatanaV02_Heavy'),
]
source_base = SOURCE_ROOT + '/Animations/Sequence2/02_Attack/02_Version_02'
target_skeleton = TARGET_MESH.get_editor_property('skeleton')
plan = []
for chain, folder, prefix, montage_prefix, new_prefix in CHAINS:
    stages = PROFILE.get_editor_property(chain)
    assert len(stages) == 4, chain
    for index in range(1, 5):
        original = asset(f'{source_base}/{folder}/{prefix}_{index:02d}_V02_Seq')
        assert original.get_editor_property('skeleton') == SOURCE_MESH.get_editor_property('skeleton')
        previous = stages[index - 1].get_editor_property('montage')
        assert previous and previous.get_name() in (f'{montage_prefix}_{index:02d}', f'{new_prefix}_{index:02d}',
                                                     f'AM_Manny_Saber_KatanaV02_Light_{index:02d}')
        assert previous.get_editor_property('skeleton') == target_skeleton
        plan.append((chain, index, original, previous, new_prefix))

retargeter = setup_retargeter()
report = {'status': 'preparing', 'retargeter': retargeter.get_path_name(), 'stages': []}
replacements = {'light_attacks': [], 'heavy_attacks': []}
for chain, index, original, previous, new_prefix in plan:
    destination = f'{ROOT}/Manny/KatanaV02/Manny_Saber_{original.get_name()}'
    sequence = unreal.load_asset(destination)
    if not sequence:
        result = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [ASSET.find_asset_data(original.get_path_name())], SOURCE_MESH, TARGET_MESH,
            retargeter, prefix='Manny_Saber_', include_referenced_assets=False,
            overwrite_existing_files=False)
        assert len(result) == 1, original.get_path_name()
        sequence = result[0].get_asset()
        assert ASSET.rename_asset(sequence.get_path_name(), destination)
    assert sequence.get_editor_property('skeleton') == target_skeleton
    # Preserve authored root travel; if a clip stores travel in pelvis instead,
    # the helper moves it into root. Then move IK targets with the feet.
    assert LIB.bake_pelvis_root_motion(sequence), destination
    assert LIB.sync_foot_ik_tracks(sequence), destination
    sequence.set_editor_property('enable_root_motion', True)
    sequence.set_editor_property('force_root_lock', True)
    assert ASSET.save_loaded_asset(sequence, only_if_is_dirty=False)

    name = f'{new_prefix}_{index:02d}'
    montage = unreal.load_asset(f'{ROOT}/Montages/{name}')
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', sequence)
        factory.set_editor_property('target_skeleton', target_skeleton)
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, ROOT + '/Montages', unreal.AnimMontage, factory)
    assert montage
    assert abs(montage.get_play_length() - sequence.get_play_length()) < .02
    assert LIB.set_montage_slot(montage, 'MeleeSlot')
    old_events = unreal.AnimationLibrary.get_animation_notify_events(previous)
    old_hit = [event for event in old_events if str(event.get_editor_property('notify_name')) == 'AscendMeleeWindow']
    if previous == montage:
        assert len(old_hit) == 1
    elif index == 1 and chain == 'light_attacks' and previous.get_play_length() < .01:
        # A failed in-place replacement shortened this one unused old montage.
        # Its pre-migration window was the authored 0.10–0.37 s interval.
        start, duration = .10, .27
    else:
        assert len(old_hit) == 1
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(old_hit[0])
        duration = unreal.AnimationLibrary.get_anim_notify_event_duration(old_hit[0])
    if previous == montage:
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(old_hit[0])
        duration = unreal.AnimationLibrary.get_anim_notify_event_duration(old_hit[0])
    assert start + duration < montage.get_play_length(), (name, start, duration)
    assert LIB.set_melee_window(montage, start, duration)
    if chain == 'heavy_attacks' and index == 4:
        assert LIB.set_melee_blink_time(montage, .12)
    for field in ('blend_in', 'blend_out'):
        montage.set_editor_property(field, previous.get_editor_property(field))
    assert LIB.get_melee_window_count(montage) == 1
    assert LIB.get_melee_blink_notify_count(montage) == (1 if chain == 'heavy_attacks' and index == 4 else 0)
    assert ASSET.save_loaded_asset(montage, only_if_is_dirty=False)
    old_stage = PROFILE.get_editor_property(chain)[index - 1]
    new_stage = unreal.AscendMeleeAttack()
    for field in ('damage', 'damage_multiplier', 'play_rate', 'combo_transition_time',
                  'hit_feedback_scale', 'blink_behind_locked_target',
                  'blink_behind_distance', 'blink_max_target_range'):
        new_stage.set_editor_property(field, old_stage.get_editor_property(field))
    new_stage.set_editor_property('montage', montage)
    replacements[chain].append(new_stage)
    report['stages'].append({'chain': chain, 'stage': index, 'source': original.get_path_name(),
                             'sequence': sequence.get_path_name(), 'montage': montage.get_path_name(),
                             'length': round(montage.get_play_length(), 4),
                             'hit_start': round(start, 4), 'hit_end': round(start + duration, 4),
                             'hit_windows': LIB.get_melee_window_count(montage),
                             'blink_notifies': LIB.get_melee_blink_notify_count(montage)})

# Apply all eight replacements after their assets are ready, retaining every other DA field.
PROFILE.modify()
for chain, stages in replacements.items():
    PROFILE.set_editor_property(chain, stages)
assert ASSET.save_loaded_asset(PROFILE, only_if_is_dirty=False)
for chain, stages in replacements.items():
    saved = PROFILE.get_editor_property(chain)
    assert len(saved) == 4
    for old, new in zip(stages, saved):
        for field in ('montage', 'damage', 'damage_multiplier', 'play_rate', 'combo_transition_time',
                      'hit_feedback_scale', 'blink_behind_locked_target',
                      'blink_behind_distance', 'blink_max_target_range'):
            assert old.get_editor_property(field) == new.get_editor_property(field), (chain, field)
report['status'] = 'complete'
Path(unreal.Paths.project_saved_dir(), 'KatanaSaberComboSetup.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_SABER_COMBOS_COMPLETE')
