"""Switch only the Saber profile's four Katana light stages to combo 01."""
import json
from pathlib import Path

import unreal

ASSET = unreal.EditorAssetLibrary
LIB = unreal.AscendMeleeEditorLibrary
ROOT = '/Game/Combat/Melee'
SOURCE_ROOT = '/Game/ArtAsset/Animations/Katana_Animations'
SOURCE_MESH = unreal.load_asset(SOURCE_ROOT + '/Demo/Mannequins/Meshes/SKM_Manny_Simple')
TARGET_MESH = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
RETARGETER = unreal.load_asset(ROOT + '/Rigs/RTG_Katana_Manny')
PROFILE = unreal.load_asset(ROOT + '/Profiles/DA_Saber_Manny')
assert SOURCE_MESH and TARGET_MESH and RETARGETER and PROFILE

target_skeleton = TARGET_MESH.get_editor_property('skeleton')
old_lights = PROFILE.get_editor_property('light_attacks')
assert len(old_lights) == 4
old_heavy = [stage.get_editor_property('montage').get_path_name()
             for stage in PROFILE.get_editor_property('heavy_attacks')]
old_weapon = [item.get_editor_property('static_mesh').get_path_name()
              for item in PROFILE.get_editor_property('weapon_attachments')]
replacements = []
report = {'status': 'preparing', 'stages': []}

for index, old_stage in enumerate(old_lights, 1):
    source = unreal.load_asset(
        f'{SOURCE_ROOT}/Animations/Sequence2/02_Attack/02_Version_02/'
        f'01_Combo_Attack_01/AS_Combo_Attack_01_{index:02d}_V02_Seq')
    assert source and source.get_editor_property('skeleton') == SOURCE_MESH.get_editor_property('skeleton')
    previous = old_stage.get_editor_property('montage')
    assert previous and previous.get_name() in (
        f'AM_Manny_Saber_KatanaV02_Light_{index:02d}',
        f'AM_Manny_Saber_KatanaV02_Light01_{index:02d}')
    assert previous.get_editor_property('skeleton') == target_skeleton

    destination = f'{ROOT}/Manny/KatanaV02/Manny_Saber_{source.get_name()}'
    sequence = unreal.load_asset(destination)
    if not sequence:
        result = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [ASSET.find_asset_data(source.get_path_name())], SOURCE_MESH, TARGET_MESH,
            RETARGETER, prefix='Manny_Saber_', include_referenced_assets=False,
            overwrite_existing_files=False)
        assert len(result) == 1, source.get_path_name()
        sequence = result[0].get_asset()
        assert ASSET.rename_asset(sequence.get_path_name(), destination)
    assert sequence.get_editor_property('skeleton') == target_skeleton
    assert LIB.bake_pelvis_root_motion(sequence), destination
    assert LIB.sync_foot_ik_tracks(sequence), destination
    sequence.set_editor_property('enable_root_motion', True)
    sequence.set_editor_property('force_root_lock', True)
    assert ASSET.save_loaded_asset(sequence, only_if_is_dirty=False)

    name = f'AM_Manny_Saber_KatanaV02_Light01_{index:02d}'
    montage = unreal.load_asset(f'{ROOT}/Montages/{name}')
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', sequence)
        factory.set_editor_property('target_skeleton', target_skeleton)
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, ROOT + '/Montages', unreal.AnimMontage, factory)
    assert montage and montage.get_editor_property('skeleton') == target_skeleton
    assert abs(montage.get_play_length() - sequence.get_play_length()) < .02
    assert LIB.set_montage_slot(montage, 'MeleeSlot')

    events = unreal.AnimationLibrary.get_animation_notify_events(previous)
    hits = [event for event in events
            if str(event.get_editor_property('notify_name')) == 'AscendMeleeWindow']
    assert len(hits) == 1, previous.get_path_name()
    start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(hits[0])
    duration = unreal.AnimationLibrary.get_anim_notify_event_duration(hits[0])
    assert start + duration < montage.get_play_length(), (name, start, duration)
    assert LIB.set_melee_window(montage, start, duration)
    for field in ('blend_in', 'blend_out'):
        montage.set_editor_property(field, previous.get_editor_property(field))
    assert LIB.get_melee_window_count(montage) == 1
    assert LIB.get_melee_blink_notify_count(montage) == 0
    assert ASSET.save_loaded_asset(montage, only_if_is_dirty=False)

    new_stage = unreal.AscendMeleeAttack()
    for field in ('damage', 'damage_multiplier', 'play_rate', 'combo_transition_time',
                  'hit_feedback_scale', 'blink_behind_locked_target',
                  'blink_behind_distance', 'blink_max_target_range'):
        new_stage.set_editor_property(field, old_stage.get_editor_property(field))
    new_stage.set_editor_property('montage', montage)
    replacements.append(new_stage)
    report['stages'].append({'stage': index, 'source': source.get_path_name(),
                             'sequence': sequence.get_path_name(),
                             'montage': montage.get_path_name(),
                             'length': round(montage.get_play_length(), 4),
                             'hit_start': round(start, 4),
                             'hit_end': round(start + duration, 4)})

PROFILE.modify()
PROFILE.set_editor_property('light_attacks', replacements)
assert ASSET.save_loaded_asset(PROFILE, only_if_is_dirty=False)
assert [stage.get_editor_property('montage').get_path_name()
        for stage in PROFILE.get_editor_property('heavy_attacks')] == old_heavy
assert [item.get_editor_property('static_mesh').get_path_name()
        for item in PROFILE.get_editor_property('weapon_attachments')] == old_weapon
report['status'] = 'complete'
Path(unreal.Paths.project_saved_dir(), 'KatanaLight01Switch.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_LIGHT01_SWITCH_COMPLETE')
