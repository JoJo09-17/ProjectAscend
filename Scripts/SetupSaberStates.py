"""Add relaxed sword locomotion, interruptible movement transitions and sword jumps."""
import unreal, json
from pathlib import Path

root = '/Game/Combat/Melee/Locomotion'
source_root = '/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2'
source_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequins/Character/Meshes/SKM_Manny')
target_mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
retargeter = unreal.load_asset('/Game/Combat/Melee/Rigs/RTG_Sword_Manny')
directions = [(6,'B_180'),(7,'B_L_45'),(4,'F_L_90'),(2,'F_L_45'),(1,'F_0'),(3,'F_R_45'),(5,'F_R_90'),(8,'B_R_45'),(6,'B_180')]
report = {'sequences': [], 'status': 'pending'}
cache = {}

def retarget(relative):
    path = source_root + '/' + relative
    if path in cache:
        return cache[path]
    original = unreal.load_asset(path)
    assert original, path
    destination = root + '/Manny/Saber_' + original.get_name()
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(path)], source_mesh, target_mesh, retargeter,
            prefix='Saber_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(results) == 1, path
        sequence = results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(), destination)
        sequence.set_editor_property('enable_root_motion', False)
        sequence.set_editor_property('force_root_lock', True)
        sequence.set_editor_property('root_motion_root_lock', unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
        assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
    cache[path] = sequence
    report['sequences'].append({'source': path, 'target': sequence.get_path_name()})
    return sequence

idle = retarget('01_Idle/Idle_Seq')
walk, run = [], []
for kind, folder, output in [('Walk','03_Walk/01_Walk',walk), ('Run','04_Run/01_Run',run)]:
    for number, direction in directions:
        output.append(retarget(f'{folder}/{number:02d}_{kind}_{direction}/{kind}_Loop_{direction}_Seq'))
blend_path = root + '/BS_Saber_RelaxedWalkRun'
blend = unreal.load_asset(blend_path)
if not blend:
    factory = unreal.BlendSpaceFactoryNew()
    factory.set_editor_property('target_skeleton', target_mesh.get_editor_property('skeleton'))
    factory.set_editor_property('preview_skeletal_mesh', target_mesh)
    blend = unreal.AssetToolsHelpers.get_asset_tools().create_asset('BS_Saber_RelaxedWalkRun',root,unreal.BlendSpace,factory)
    assert unreal.AscendMeleeEditorLibrary.build_saber_blend_space(blend, idle, walk, run)
    samples = list(blend.get_editor_property('sample_data'))
    for index,(number,direction) in enumerate(directions):
        for offset,kind,folder,speed in [(1,'Walk','03_Walk/04_Walk_RM',200),(2,'Run','04_Run/03_Run_RM',600)]:
            rm = unreal.load_asset(f'{source_root}/{folder}/{number:02d}_{kind}_{direction}_RM/{kind}_Loop_{direction}_RM_Seq')
            assert rm
            authored = unreal.AscendMeleeEditorLibrary.get_authored_movement_speed(rm)
            samples[index*3+offset].set_editor_property('rate_scale',max(.25,min(3.0,speed/authored)) if authored>20 else 1.0)
    blend.set_editor_property('sample_data',samples)
    assert unreal.EditorAssetLibrary.save_loaded_asset(blend,only_if_is_dirty=False)

profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
for combat, property_name in [(False,'relaxed_movement'),(True,'combat_movement')]:
    clips = unreal.AscendSaberMovementClips()
    tag = '_Combat' if combat else ''
    for kind, folder in [('Walk', '03_Walk/02_Walk_Combat' if combat else '03_Walk/01_Walk'),
                         ('Run', '04_Run/02_Run_Combat' if combat else '04_Run/01_Run')]:
        for phase in ['Start','Stop']:
            sequences = [retarget(f'{folder}/{number:02d}_{kind}{tag}_{direction}/{kind}{tag}_{phase}_{direction}_Seq') for number,direction in directions]
            clips.set_editor_property(f'{kind.lower()}_{phase.lower()}',sequences)
    jump_folder = '05_Jump/02_Jump_Combat/01_Jump_Combat_0' if combat else '05_Jump/01_Jump/01_Jump_0'
    for phase in ['Start','Loop','End']:
        source_phase = 'Stop' if phase == 'End' and not combat else phase
        clips.set_editor_property('jump_'+phase.lower(),retarget(f'{jump_folder}/Jump{tag}_{source_phase}_0_Seq'))
    profile.set_editor_property(property_name,clips)

for property_name, path in {
    'idle_to_combat':'01_Idle/Idle_To_Idle_Combat_Seq',
    'combat_to_idle':'01_Idle/Idle_Combat_To_Idle_Seq',
    'walk_to_combat':'03_Walk/07_Walk_to_Walk_Combat/Walk_to_Walk_Combat_Seq',
    'combat_to_walk':'03_Walk/08_Walk_Combat_to_Walk/Walk_Combat_to_Walk_Seq',
    'run_to_combat':'04_Run/05_Run_to_Run_Combat/Run_to_Run_Combat_Seq',
    'combat_to_run':'04_Run/06_Run_Combat_to_Run/Run_Combat_to_Run_Seq',
}.items():
    profile.set_editor_property(property_name,retarget(path))
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,only_if_is_dirty=False)
bp = unreal.load_asset(root+'/ABP_Saber_Manny')
assert unreal.AscendMeleeEditorLibrary.configure_saber_state_variants(bp,blend,idle,profile), 'Saber graph configuration failed'
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
assert unreal.EditorAssetLibrary.save_loaded_asset(target_mesh.get_editor_property('skeleton'),only_if_is_dirty=False)
report.update({'status':'complete','relaxed_blendspace':blend_path,'blueprint':bp.get_path_name()})
Path(unreal.Paths.project_saved_dir(),'SaberStatesSetup.json').write_text(json.dumps(report,indent=2))
unreal.log('SABER_STATES_CONFIGURED')
