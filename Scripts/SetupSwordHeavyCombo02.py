"""Retarget the second purchased combo as the Saber heavy chain and author its montages."""
import unreal, json
from pathlib import Path

tools = unreal.AssetToolsHelpers.get_asset_tools()
root = '/Game/Combat/Melee'
source_root = '/Game/ArtAsset/Animations/Sword_Animations'
dest_folder = root + '/Manny/SwordAttack02'

# The shipped light combo is the known-good tuning for this character and weapon, so the
# heavy chain reuses its window timing (start, duration) stage by stage.
WINDOWS = [(.10, .27), (.13, .48), (.10, .22), (.17, .40)]
BLEND = .10


def load(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return asset


source = load(source_root + '/Demo/Mannequins/Character/Meshes/SKM_Manny')
target = load('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rtg = load(root + '/Rigs/RTG_Sword_Manny')
profile = load(root + '/Profiles/DA_Saber_Manny')
heavy_before = profile.get_editor_property('heavy_attack').get_editor_property('montage').get_path_name()

# Blade tip proxy for the timing sanity check.
attachment = profile.get_editor_property('weapon_attachments')[0]
offset = attachment.get_editor_property('offset')
TIP = unreal.Vector(0.0, attachment.get_editor_property('static_mesh').get_bounds().box_extent.y * 0.92, 0.0)


def window_speed_ratio(sequence, start, duration, samples=120):
    """Mean tip speed inside the window relative to the stage's peak speed."""
    length = sequence.get_play_length()
    points = []
    for k in range(samples + 1):
        t = length * k / samples
        points.append((t, (unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'hand_r', t, False) * offset).transform_location(TIP)))
    speeds = [(points[k][0], (points[k][1] - points[k - 1][1]).length() / (points[k][0] - points[k - 1][0])) for k in range(1, len(points))]
    peak = max(s for _, s in speeds)
    inside = [s for t, s in speeds if start <= t <= start + duration]
    return (round(sum(inside) / len(inside) / peak, 3) if inside and peak > 0 else 0.0), round(peak, 1)


report = {'status': 'preparing', 'source_root': source_root, 'dest_folder': dest_folder,
          'heavy_before': heavy_before, 'attacks': []}
attacks = []
for i in range(1, 5):
    source_path = f'{source_root}/Animations/Sequence2/02_Attack/02_Combo_Attack_02/Combo_Attack_02_{str(i).zfill(2)}_Seq'
    original = load(source_path)
    assert original.get_editor_property('skeleton') == source.get_editor_property('skeleton')

    seq_path = f'{dest_folder}/Manny_Saber_{original.get_name()}'
    seq = unreal.load_asset(seq_path)
    if not seq:
        result = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(source_path)], source, target, rtg,
            prefix='Manny_Saber_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(result) == 1, f'retarget produced {len(result)} assets'
        seq = result[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(seq.get_path_name(), seq_path)
    assert seq.get_editor_property('skeleton') == target.get_editor_property('skeleton')
    assert unreal.AscendMeleeEditorLibrary.bake_pelvis_root_motion(seq)
    seq.set_editor_property('enable_root_motion', True)
    seq.set_editor_property('force_root_lock', True)
    unreal.EditorAssetLibrary.save_loaded_asset(seq, only_if_is_dirty=False)

    name = 'AM_Manny_Saber_Heavy_02_' + str(i).zfill(2)
    montage_path = root + '/Montages/' + name
    montage = unreal.load_asset(montage_path)
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', seq)
        factory.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
        montage = tools.create_asset(name, root + '/Montages', unreal.AnimMontage, factory)
    assert unreal.AscendMeleeEditorLibrary.set_montage_slot(montage, 'MeleeSlot')
    start, duration = WINDOWS[i - 1]
    assert unreal.AscendMeleeEditorLibrary.set_melee_window(montage, start, duration)
    for key in ('blend_in', 'blend_out'):
        blend = montage.get_editor_property(key)
        blend.set_editor_property('blend_time', BLEND)
        montage.set_editor_property(key, blend)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, only_if_is_dirty=False)
    assert unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage) == 1

    ratio, peak = window_speed_ratio(seq, start, duration)
    attack = unreal.AscendMeleeAttack()
    attack.set_editor_property('montage', montage)
    attacks.append(attack)
    report['attacks'].append({
        'source': original.get_path_name(),
        'sequence': seq.get_path_name(),
        'montage': montage.get_path_name(),
        'length': round(seq.get_play_length(), 3),
        'hit_start': start, 'hit_end': round(start + duration, 3),
        'peak_tip_speed': peak,
        # Below ~0.25 the copied window may sit on a slow part of this animation.
        'window_speed_ratio': ratio,
        'needs_review': ratio < .25,
    })

Path(unreal.Paths.project_saved_dir(), 'SwordHeavyCombo02Setup.json').write_text(json.dumps(report, indent=2))
report['status'] = 'assets_ready'
unreal.log('SWORD_HEAVY_COMBO_02_ASSETS_READY')
