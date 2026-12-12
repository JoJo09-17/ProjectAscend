"""Retarget Archer Attack_02 and migrate Archer to symmetric ranged combo stages.

Run in the editor after building the combat module. Existing light stages and their
notifies are retained; reruns preserve per-stage tuning and don't retarget twice.
"""
import json
from pathlib import Path
import unreal

ROOT = '/Game/Combat/Ranged'
SOURCE = '/Game/ArtAsset/Animations/Archer'
FOLDER = SOURCE + '/Animation/Sequence/02_Attack/02_Combo_Attack_02'
DEST = ROOT + '/Manny/HeavyAttack02'
LIB = unreal.AscendMeleeEditorLibrary
EA = unreal.EditorAssetLibrary

def load(path):
    obj = unreal.load_asset(path)
    assert obj, path
    return obj

profile = load('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
light_before = [s.montage.get_path_name() for s in profile.ranged_light_stages] or [m.get_path_name() for m in profile.ranged_light_montages]
assert len(light_before) == 4
shot_before = [str(profile.get_editor_property(p)) for p in ['ranged_light_attack', 'ranged_heavy_attack', 'enemy_ranged_attack']]
source = load(SOURCE + '/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple')
target = load('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
retargeter = load(ROOT + '/Rigs/RTG_Archer_Manny')
tools = unreal.AssetToolsHelpers.get_asset_tools()
registry = unreal.AssetRegistryHelpers.get_asset_registry()
montages = []
releases = [[12/30], [19/30], [11/30, 22/30], [15/30]]
opens = [15/30, 23/30, 26/30, 19/30]
for index in range(1, 5):
    name = 'AS_Combo_Attack_02_%02d_Seq' % index
    seq_path = DEST + '/Manny_ArcherHeavy_' + name
    sequence = unreal.load_asset(seq_path) if EA.does_asset_exist(seq_path) else None
    if not sequence:
        data = registry.get_asset_by_object_path(FOLDER + '/' + name + '.' + name)
        assert data.is_valid()
        outputs = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [data], source, target, retargeter, prefix='Manny_ArcherHeavy_',
            include_referenced_assets=False, overwrite_existing_files=False)
        assert len(outputs) == 1
        sequence = outputs[0].get_asset()
        assert EA.rename_asset(sequence.get_path_name(), seq_path)
        assert LIB.bake_pelvis_root_motion(sequence)
        sequence.set_editor_property('enable_root_motion', True)
        sequence.set_editor_property('force_root_lock', True)
        sequence.set_editor_property('root_motion_root_lock', unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert LIB.sync_foot_ik_tracks(sequence)
        assert EA.save_loaded_asset(sequence, only_if_is_dirty=False)
    assert sequence.get_editor_property('skeleton') == target.get_editor_property('skeleton')
    montage_name = 'AM_Manny_Archer_Heavy_02_%02d' % index
    montage_path = ROOT + '/Montages/' + montage_name
    montage = unreal.load_asset(montage_path) if EA.does_asset_exist(montage_path) else None
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', sequence)
        factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
        montage = tools.create_asset(montage_name, ROOT + '/Montages', unreal.AnimMontage, factory)
        assert LIB.set_montage_slot(montage, 'RangedSlot')
        assert LIB.set_ranged_combo_timing(montage, releases[index-1], opens[index-1], sequence.get_play_length()-.15, .1)
        assert EA.save_loaded_asset(montage, only_if_is_dirty=False)
    montages.append(montage)

if not profile.ranged_light_stages:
    profile.set_editor_property('ranged_light_stages', [unreal.AscendRangedComboStage(montage=load(p)) for p in light_before])
if not profile.ranged_heavy_stages:
    profile.set_editor_property('ranged_heavy_stages', [unreal.AscendRangedComboStage(montage=m) for m in montages])
assert [s.montage for s in profile.ranged_heavy_stages] == montages
assert [s.montage.get_path_name() for s in profile.ranged_light_stages] == light_before
assert shot_before == [str(profile.get_editor_property(p)) for p in ['ranged_light_attack', 'ranged_heavy_attack', 'enemy_ranged_attack']]
for style in ['Archer', 'Fighter', 'Saber']:
    da = load('/Game/Combat/Melee/Profiles/DA_' + style + '_Manny')
    da.set_editor_property('allow_mixed_combos', True)
    assert EA.save_loaded_asset(da, only_if_is_dirty=False)
report = {
    'status': 'complete', 'profile': profile.get_path_name(), 'light_preserved': light_before,
    'heavy': [{'montage': m.get_path_name(), 'releases': list(LIB.get_ranged_release_times(m)),
               'combo_open': LIB.get_ranged_timing(m).y} for m in montages],
    'mixed_styles': ['Archer', 'Fighter', 'Saber'], 'shot_defaults_preserved': True,
}
Path(unreal.Paths.project_saved_dir(), 'ArcherHeavyCombo02Setup.json').write_text(json.dumps(report, indent=2))
unreal.log('ARCHER_HEAVY_COMBO_02_SETUP_COMPLETE')
