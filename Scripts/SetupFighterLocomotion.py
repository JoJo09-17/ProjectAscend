"""Retarget Fighter locomotion, build its blend spaces and configure the Fighter anim blueprint."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Fighter'
MANNY = ROOT + '/Manny'
SOURCE_ROOT = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
source_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
target_mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
assert source_mesh and target_mesh
target_skeleton = target_mesh.get_editor_property('skeleton')
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.AscendMeleeEditorLibrary

# Direction order the blend space builder places samples in: back, back-left, left, front-left,
# front, front-right, right, back-right, back.
DIRECTIONS = [(6, 'B_180'), (7, 'B_L_45'), (4, 'F_L_90'), (2, 'F_L_45'), (1, 'F_0'),
              (3, 'F_R_45'), (5, 'F_R_90'), (8, 'B_R_45'), (6, 'B_180')]


def load(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return asset


# The purchased Fighter pack ships its own UE4 mannequin, so it needs its own source rig and
# retargeter next to the Saber ones; the target rig is the shared project Manny rig.
# The source rig is duplicated because it must keep the chain definitions, but the retargeter
# is created empty: a duplicated one carries retarget poses keyed to another skeleton's bone
# indices and crashes AutoAlignAllBones.
ikr_source_path = ROOT + '/Rigs/IKR_FighterSource'
rig = unreal.load_asset(ikr_source_path) or unreal.EditorAssetLibrary.duplicate_asset('/Game/Combat/Melee/Rigs/IKR_Manny', ikr_source_path)
rig_controller = unreal.IKRigController.get_controller(rig)
assert rig_controller.set_skeletal_mesh(source_mesh)
assert rig_controller.is_skeletal_mesh_compatible(source_mesh)
# The duplicated chains were authored for the project Manny; regenerate them for the pack's
# own skeleton, otherwise the retargeter resolves chains that do not exist and AutoAlign asserts.
rig_controller.apply_auto_generated_retarget_definition()
unreal.EditorAssetLibrary.save_loaded_asset(rig, only_if_is_dirty=False)
rtg_path = ROOT + '/Rigs/RTG_Fighter_Manny'
if unreal.EditorAssetLibrary.does_asset_exist(rtg_path):
    assert unreal.EditorAssetLibrary.delete_asset(rtg_path)
factory = unreal.IKRetargetFactory()
rtg = tools.create_asset('RTG_Fighter_Manny', ROOT + '/Rigs', unreal.IKRetargeter, factory)
assert rtg
controller = unreal.IKRetargeterController.get_controller(rtg)
for side, ik in [(unreal.RetargetSourceOrTarget.SOURCE, rig), (unreal.RetargetSourceOrTarget.TARGET, load('/Game/Combat/Melee/Rigs/IKR_Manny'))]:
    controller.set_ik_rig(side, ik)
    controller.assign_ik_rig_to_all_ops(side, ik)
    controller.reset_retarget_pose('Default Pose', [], side)
controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
unreal.EditorAssetLibrary.save_loaded_asset(rtg, only_if_is_dirty=False)
SOURCE_CHAIN_COUNT = len(rig_controller.get_retarget_chains())

report = {'sequences': [], 'blendspaces': {}, 'source_chains': SOURCE_CHAIN_COUNT, 'status': 'pending'}


def retarget(relative):
    """Retarget one pack clip onto the project Manny as an in-place locomotion clip."""
    path = SOURCE_ROOT + '/' + relative
    original = load(path)
    destination = MANNY + '/Fighter_' + original.get_name()
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(path)], source_mesh, target_mesh, rtg,
            prefix='Fighter_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(results) == 1, path
        sequence = results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(), destination)
        # In-place locomotion: root motion off, first frame locked, feet re-synced to IK goals.
        sequence.set_editor_property('enable_root_motion', False)
        sequence.set_editor_property('force_root_lock', True)
        sequence.set_editor_property('root_motion_root_lock', unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert library.sync_foot_ik_tracks(sequence)
    assert sequence.get_editor_property('skeleton') == target_skeleton, path
    unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
    report['sequences'].append({'source': path, 'target': sequence.get_path_name()})
    return sequence


def rm_clip(number, direction, candidates):
    """Pack naming is <Kind>_<Direction>_Loop_RM_Seq; try each folder in priority order."""
    for folder, kind in candidates:
        asset = unreal.load_asset(f'{SOURCE_ROOT}/{folder}/{number:02d}_{kind}_{direction}_RM/{kind}_{direction}_Loop_RM_Seq')
        if asset:
            return asset
    raise AssertionError((number, direction, candidates))


def build_blend(name, idle, walk, run, walk_rm, run_rm):
    path = ROOT + '/' + name
    blend = unreal.load_asset(path)
    if not blend:
        factory = unreal.BlendSpaceFactoryNew()
        factory.set_editor_property('target_skeleton', target_skeleton)
        factory.set_editor_property('preview_skeletal_mesh', target_mesh)
        blend = tools.create_asset(name, ROOT, unreal.BlendSpace, factory)
        assert library.build_saber_blend_space(blend, idle, walk, run)
        # Step frequency follows the pack's own root-motion clips for this speed reference.
        samples = list(blend.get_editor_property('sample_data'))
        for index, (number, direction) in enumerate(DIRECTIONS):
            for offset, speed, candidates in [(1, 200, walk_rm), (2, 600, run_rm)]:
                rm = rm_clip(number, direction, candidates)
                authored = library.get_authored_movement_speed(rm)
                samples[index * 3 + offset].set_editor_property(
                    'rate_scale', max(.25, min(3.0, speed / authored)) if authored > 20 else 1.0)
        blend.set_editor_property('sample_data', samples)
        assert unreal.EditorAssetLibrary.save_loaded_asset(blend, only_if_is_dirty=False)
    report['blendspaces'][name] = path
    return blend


idle_relaxed = retarget('01_Idle/Idle_Seq')
idle_combat = retarget('01_Idle/Idle_Combat_Seq')
walk_relaxed = [retarget(f'02_Walk/02_Walk_IP/{number:02d}_Walk_{direction}_IP/Walk_{direction}_Loop_IP_Seq') for number, direction in DIRECTIONS]
run_relaxed = [retarget(f'03_Run/02_Run_IP/01_Run/{number:02d}_Run_{direction}_IP/Run_{direction}_Loop_IP_Seq') for number, direction in DIRECTIONS]
walk_combat = [retarget(f'02_Walk/04_Walk_Combat_IP/{number:02d}_Walk_Combat_{direction}_IP/Walk_Combat_{direction}_Loop_IP_Seq') for number, direction in DIRECTIONS]
run_combat = [retarget(f'03_Run/02_Run_IP/02_Run_Combat/{number:02d}_Run_{direction}_IP/Run_Combat_{direction}_Loop_IP_Seq') for number, direction in DIRECTIONS]

RUN_RM = [('03_Run/01_Run_RM/02_Run_Combat', 'Run_Combat'), ('03_Run/01_Run_RM/01_Run', 'Run')]
combat_blend = build_blend('BS_Fighter_WalkRun', idle_combat, walk_combat, run_combat,
                           [('02_Walk/03_Walk_Combat_RM', 'Walk_Combat')], RUN_RM)
relaxed_blend = build_blend('BS_Fighter_RelaxedWalkRun', idle_relaxed, walk_relaxed, run_relaxed,
                            [('02_Walk/01_Walk_RM', 'Walk')], RUN_RM)

bp_path = ROOT + '/ABP_Fighter_Manny'
blueprint = unreal.load_asset(bp_path) or unreal.EditorAssetLibrary.duplicate_asset('/Game/Characters/Mannequins/Animations/ABP_Manny', bp_path)
assert library.configure_combat_locomotion(blueprint, combat_blend, idle_combat, unreal.AscendCombatProfileStyle.FIGHTER)
assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint)

# The profile is created here so the anim blueprint and the mesh can point at it right away.
profile_path = '/Game/Combat/Melee/Profiles/DA_Fighter_Manny'
profile = unreal.load_asset(profile_path)
if not profile:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendMeleeProfile)
    profile = tools.create_asset('DA_Fighter_Manny', '/Game/Combat/Melee/Profiles', unreal.AscendMeleeProfile, factory)
profile.set_editor_property('combat_style', unreal.AscendCombatProfileStyle.FIGHTER)
profile.set_editor_property('locomotion_anim_class', unreal.EditorAssetLibrary.load_blueprint_class(bp_path))
profile.set_editor_property('always_combat_pose', True)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)

report.update({'status': 'complete', 'profile': profile.get_path_name(), 'blueprint': bp_path,
               'retargeter': rtg.get_path_name(), 'sequence_count': len(report['sequences'])})
Path(unreal.Paths.project_saved_dir(), 'FighterLocomotionSetup.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_LOCOMOTION_CONFIGURED')
