"""Retarget Fighter movement states, dodge and hit clips, then author their montages."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Fighter'
MANNY = ROOT + '/Manny'
MONTAGES = ROOT + '/Montages'
SOURCE_ROOT = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
source_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
target_mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rtg = unreal.load_asset(ROOT + '/Rigs/RTG_Fighter_Manny')
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
assert source_mesh and target_mesh and rtg and profile
target_skeleton = target_mesh.get_editor_property('skeleton')
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.AscendMeleeEditorLibrary

DIRECTIONS = [(6, 'B_180'), (7, 'B_L_45'), (4, 'F_L_90'), (2, 'F_L_45'), (1, 'F_0'),
              (3, 'F_R_45'), (5, 'F_R_90'), (8, 'B_R_45'), (6, 'B_180')]
report = {'sequences': [], 'montages': [], 'status': 'pending'}


def retarget(relative, in_place=True):
    path = SOURCE_ROOT + '/' + relative
    original = unreal.load_asset(path)
    assert original, path
    destination = MANNY + '/Fighter_' + original.get_name()
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(path)], source_mesh, target_mesh, rtg,
            prefix='Fighter_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(results) == 1, path
        sequence = results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(), destination)
        if in_place:
            sequence.set_editor_property('enable_root_motion', False)
            sequence.set_editor_property('force_root_lock', True)
            sequence.set_editor_property('root_motion_root_lock', unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
            assert library.sync_foot_ik_tracks(sequence)
    assert sequence.get_editor_property('skeleton') == target_skeleton, path
    unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
    report['sequences'].append({'source': path, 'target': sequence.get_path_name()})
    return sequence


def montage(name, sequence, slot, blend_in, blend_out, window=None):
    path = f'{MONTAGES}/{name}'
    asset = unreal.load_asset(path)
    if not asset:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', sequence)
        factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
        asset = tools.create_asset(name, MONTAGES, unreal.AnimMontage, factory)
    assert library.set_montage_slot(asset, slot)
    if window:
        assert library.set_melee_window(asset, window[0], window[1])
    for key, time in (('blend_in', blend_in), ('blend_out', blend_out)):
        blend = asset.get_editor_property(key)
        blend.set_editor_property('blend_time', time)
        asset.set_editor_property(key, blend)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    report['montages'].append({'montage': asset.get_path_name(), 'slot': slot})
    return asset


# Walk and run start/stop for both stances. Folder and file naming differ per family: the
# combat run clips live in the plain run folders while their files carry the Combat tag.
STANCES = [
    (False, '', [('Walk', '02_Walk/02_Walk_IP', '{n:02d}_Walk_{d}_IP'),
                 ('Run', '03_Run/02_Run_IP/01_Run', '{n:02d}_Run_{d}_IP')]),
    (True, 'Combat_', [('Walk', '02_Walk/04_Walk_Combat_IP', '{n:02d}_Walk_Combat_{d}_IP'),
                       ('Run', '03_Run/02_Run_IP/02_Run_Combat', '{n:02d}_Run_{d}_IP')]),
]
for combat, tag, families in STANCES:
    clips = unreal.AscendSaberMovementClips()
    for kind, base, pattern in families:
        for phase, field in [('Start', 'start'), ('End', 'stop')]:
            sequences = [retarget(f'{base}/{pattern.format(n=number, d=direction)}/{kind}_{tag}{direction}_{phase}_IP_Seq')
                         for number, direction in DIRECTIONS]
            clips.set_editor_property(f'{kind.lower()}_{field}', sequences)
    for phase, source in [('Start', 'Jump_0_Start_Seq'), ('Loop', 'Jump_0_Loop_Seq'), ('End', 'Jump_0_End_Seq')]:
        clips.set_editor_property('jump_' + phase.lower(), retarget('04_Jump/01_Jump/' + source))
    profile.set_editor_property('combat_movement' if combat else 'relaxed_movement', clips)
    report.setdefault('state_clips', {})['combat' if combat else 'relaxed'] = 'configured'

for field, source in [('idle_to_combat', '01_Idle/Idle_to_Idle_Combat_Seq'),
                      ('combat_to_idle', '01_Idle/Idle_Combat_to_Idle_Seq')]:
    profile.set_editor_property(field, retarget(source))

# Dodge clips: eight directions plus the run hand-off, played as pose-only montages. The array
# order must match FAscendDodgeClips/FAscendSaberMovementClips: back, back-left, left,
# front-left, front, front-right, right, back-right, back (the ninth repeats back for the wrap).
dodge_order = [(6, 'Back'), (7, 'Back_L_45'), (2, 'L'), (3, 'Front_L_45'), (4, 'Front'),
               (5, 'Front_R_45'), (6, 'R'), (8, 'Back_R_45'), (6, 'Back')]
dodges = []
for _, direction in dodge_order:
    dodges.append(montage(f'AM_Manny_Fighter_Dodge_{direction}', retarget(f'05_Dodge/01_Dodge/Dodge_{direction}_Seq'),
                          'MeleeSlot', .05, .12))
clips = unreal.AscendDodgeClips()
clips.set_editor_property('directional', dodges)
clips.set_editor_property('to_run', montage('AM_Manny_Fighter_Dodge_ToRun', retarget('05_Dodge/03_Dodge_to_Run/Dodge_to_Run_F_Seq'), 'MeleeSlot', .05, .12))
clips.set_editor_property('play_rate', 1.0)
clips.set_editor_property('blend_in_time', .05)
profile.set_editor_property('dodge', clips)

for direction, field in [('F', 'hit_front_montage'), ('B', 'hit_back_montage'), ('L', 'hit_left_montage'), ('R', 'hit_right_montage')]:
    profile.set_editor_property(field, montage(f'AM_Manny_Fighter_Hit_{direction}',
                                               retarget(f'07_Hit/Hit_{direction}_Seq'), 'HitReactionSlot', .06, .12))

assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)
bp = unreal.load_asset(ROOT + '/ABP_Fighter_Manny')
relaxed_blend = unreal.load_asset(ROOT + '/BS_Fighter_RelaxedWalkRun')
assert library.configure_combat_state_variants(bp, relaxed_blend, unreal.load_asset(MANNY + '/Fighter_Idle_Seq'), profile), 'Fighter graph configuration failed'
assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)

report.update({'status': 'complete', 'sequence_count': len(report['sequences']), 'montage_count': len(report['montages']),
               'dodge_directions': [d for _, d in dodge_order]})
Path(unreal.Paths.project_saved_dir(), 'FighterStatesSetup.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_STATES_CONFIGURED')
