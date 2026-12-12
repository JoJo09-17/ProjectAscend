"""Repair only hand IK tracks and the blade ribbon renderer's axis interpretation."""
import json
import math
from pathlib import Path
import unreal

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
report = {'sequences': [], 'status': 'running'}
registry = unreal.AssetRegistryHelpers.get_asset_registry()
sequences = {}
for path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny', '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    profile = unreal.load_asset(path)
    montages = [a.montage for a in list(profile.light_attacks) + list(profile.heavy_attacks)]
    for prop in ('saber_skill1', 'saber_skill2', 'saber_ultimate'):
        skill = profile.get_editor_property(prop)
        if skill:
            montages += [s.montage for s in skill.stages if s.montage]
    for montage in montages:
        for dep in registry.get_dependencies(montage.get_outer().get_path_name(), unreal.AssetRegistryDependencyOptions(include_hard_package_references=True)):
            asset = unreal.load_asset(str(dep))
            if isinstance(asset, unreal.AnimSequence):
                sequences[asset.get_path_name()] = asset

bones = ('root', 'pelvis', 'hand_r', 'hand_l', 'ik_hand_r', 'ik_hand_l', 'ik_hand_gun', 'foot_l', 'foot_r', 'ik_foot_l', 'ik_foot_r')
def capture(sequence):
    samples = []
    for i in range(21):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, sequence.get_play_length() * i / 20, unreal.AnimPoseEvaluationOptions())
        samples.append({bone: unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD) for bone in bones})
    return samples

def angle(a, b):
    dot = abs(a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w)
    return math.degrees(2 * math.acos(min(1., dot)))

for path, sequence in sequences.items():
    before = capture(sequence)
    assert unreal.AscendMeleeEditorLibrary.sync_hand_ik_tracks(sequence), path
    after = capture(sequence)
    row = {'path': path, 'before_error_cm': 0., 'after_error_cm': 0., 'after_error_deg': 0., 'unchanged_pose_error_cm': 0.}
    for a, b in zip(before, after):
        for ik, fk in (('ik_hand_r', 'hand_r'), ('ik_hand_l', 'hand_l'), ('ik_hand_gun', 'hand_r')):
            row['before_error_cm'] = max(row['before_error_cm'], (a[ik].translation-a[fk].translation).length())
            row['after_error_cm'] = max(row['after_error_cm'], (b[ik].translation-b[fk].translation).length())
            row['after_error_deg'] = max(row['after_error_deg'], angle(b[ik].rotation, b[fk].rotation))
        for bone in ('root', 'pelvis', 'hand_r', 'hand_l', 'foot_l', 'foot_r', 'ik_foot_l', 'ik_foot_r'):
            row['unchanged_pose_error_cm'] = max(row['unchanged_pose_error_cm'], (a[bone].translation-b[bone].translation).length())
            assert angle(a[bone].rotation, b[bone].rotation) < .1, (path, bone)
    report['sequences'].append(row)
    assert row['after_error_cm'] < 1. and row['after_error_deg'] < 1., row
    assert row['unchanged_pose_error_cm'] < .01, row
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, False)

system = unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_Trail')
report['ribbon_renderers_fixed'] = unreal.AscendMeleeEditorLibrary.fix_blade_ribbon_facing(system)
assert report['ribbon_renderers_fixed'] > 0
assert unreal.EditorAssetLibrary.save_loaded_asset(system, False)
report['status'] = 'passed'
Path(unreal.Paths.project_saved_dir(), 'KatanaHandIKRepair.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('KATANA_HAND_IK_AND_RIBBON_FIXED', len(report['sequences']))
