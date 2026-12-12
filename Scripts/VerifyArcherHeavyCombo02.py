"""Check the saved attack migration, notify timing, root motion and animated foot IK."""
import json
import math
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
setup = json.loads((saved / 'ArcherHeavyCombo02Setup.json').read_text())
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
target = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
lib = unreal.AscendMeleeEditorLibrary
assert profile and len(profile.ranged_light_stages) == len(profile.ranged_heavy_stages) == 4
assert [s.montage.get_path_name() for s in profile.ranged_light_stages] == setup['light_preserved']
assert 'Backward' in profile.ranged_light_stages[2].montage.get_name()
assert profile.ranged_heavy_attack.pierce_enemies and profile.ranged_heavy_attack.projectile_profile
for style in ['Saber', 'Archer', 'Fighter']:
    da = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_' + style + '_Manny')
    assert da.allow_mixed_combos
report = []
for i, stage in enumerate(profile.ranged_heavy_stages):
    montage = stage.montage
    assert montage.get_name() == 'AM_Manny_Archer_Heavy_02_%02d' % (i + 1)
    assert str(lib.get_montage_slot(montage)) == 'RangedSlot'
    assert montage.get_editor_property('skeleton') == target.get_editor_property('skeleton')
    assert lib.get_melee_window_count(montage) == 0
    times = list(lib.get_ranged_release_times(montage))
    timing = lib.get_ranged_timing(montage)
    assert len(times) == (2 if i == 2 else 1)
    assert 0 < times[0] <= times[-1] < timing.y < timing.z < montage.get_play_length()
    sequence = unreal.load_asset('/Game/Combat/Ranged/Manny/HeavyAttack02/Manny_ArcherHeavy_AS_Combo_Attack_02_%02d_Seq' % (i + 1))
    assert sequence and sequence.get_editor_property('enable_root_motion') and sequence.get_editor_property('force_root_lock')
    max_position = max_angle = 0.0
    for phase in [0, .125, .25, .375, .5, .625, .75, .875, 1]:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, phase * sequence.get_play_length(), unreal.AnimPoseEvaluationOptions())
        for side in ['l', 'r']:
            foot = unreal.AnimPoseExtensions.get_bone_pose(pose, 'foot_' + side, unreal.AnimPoseSpaces.WORLD)
            ik = unreal.AnimPoseExtensions.get_bone_pose(pose, 'ik_foot_' + side, unreal.AnimPoseSpaces.WORLD)
            distance = (foot.translation - ik.translation).length()
            dot = abs(sum(getattr(foot.rotation, k) * getattr(ik.rotation, k) for k in ['x', 'y', 'z', 'w']))
            angle = math.degrees(2 * math.acos(min(1.0, dot)))
            assert math.isfinite(distance) and distance < 1.0, (sequence.get_name(), phase, side, distance)
            assert math.isfinite(angle) and angle < 2.0, (sequence.get_name(), phase, side, angle)
            max_position = max(max_position, distance)
            max_angle = max(max_angle, angle)
    report.append({'montage': montage.get_path_name(), 'releases': times, 'open': timing.y,
                   'ik_position_error_cm': max_position, 'ik_rotation_error_deg': max_angle})
(saved / 'ArcherHeavyCombo02Verification.json').write_text(json.dumps({'status': 'complete', 'heavy': report}, indent=2))
unreal.log('ARCHER_HEAVY_COMBO_02_VERIFIED')
