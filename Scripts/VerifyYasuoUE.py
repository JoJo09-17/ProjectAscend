"""Verify imported Yasuo assets and sampled bone motion in a fresh UE editor."""
import json
from pathlib import Path
import traceback
import unreal

root = '/Game/Characters/Yasuo'
project = Path(unreal.Paths.project_dir())
manifest = json.loads((project / 'ThirdPartyAssets/Yasuo/manifest.json').read_text(encoding='utf-8'))
out = project / 'Saved/YasuoVerifyReport.json'
report = {'status': 'started', 'animations': [], 'textures': [], 'slots': [], 'samples': {}}

try:
    mesh = unreal.load_asset(root + '/Mesh/SK_Yasuo')
    assert isinstance(mesh, unreal.SkeletalMesh)
    skeleton = mesh.get_editor_property('skeleton')
    assert skeleton
    ext = mesh.get_bounds().box_extent
    report['bounds_cm'] = [ext.x, ext.y, ext.z]
    assert 40 < ext.z < 300, report['bounds_cm']
    slots = mesh.get_editor_property('materials')
    assert len(slots) == 6
    for slot in slots:
        name = str(slot.get_editor_property('material_slot_name'))
        assert 'spike' not in name.lower() and 'fire' not in name.lower(), name
        material = slot.get_editor_property('material_interface')
        assert material and material.get_path_name().startswith(root + '/Materials/'), name
        report['slots'].append({'name': name, 'material': material.get_path_name()})
    for entry in manifest['textures']:
        filename = Path(entry['path'])
        name = 'T_' + filename.stem.replace('yasuo_', 'Yasuo_')
        texture = unreal.load_asset(root + '/Textures/' + name)
        assert isinstance(texture, unreal.Texture2D), name
        report['textures'].append(texture.get_path_name())
    for entry in manifest['actions']:
        name = Path(entry['path']).stem.replace('-', 'Neg')
        anim = unreal.load_asset(root + '/Animations/' + name)
        assert isinstance(anim, unreal.AnimSequence), name
        assert anim.get_editor_property('skeleton') == skeleton, name
        assert anim.get_editor_property('sequence_length') > 0, name
        report['animations'].append(name)
    assert len(report['animations']) == 41
    assert len(report['textures']) == 5
    all_assets = list(unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False))
    report['asset_count'] = len(all_assets)
    assert len(all_assets) == 54, len(all_assets)
    assert not any('spike' in path.lower() or 'fire' in path.lower() for path in all_assets)
    report['mesh_referencers'] = [str(ref) for ref in
                                  unreal.EditorAssetLibrary.find_package_referencers_for_asset(
                                      mesh.get_path_name(), False)]
    probe_anim = unreal.load_asset(root + '/Animations/A_Yasuo_run1')
    for bone_name in [*(f'Spike_{i}' for i in range(1, 7)),
                      'Fire_Root', 'Fire_Root_2', 'Fire_Root_3', 'Fire_Root_4']:
        assert not unreal.AnimationLibrary.does_bone_name_exist(probe_anim, bone_name), bone_name
    for short in ['run1', 'idle1', 'attack1']:
        anim = unreal.load_asset(root + '/Animations/A_Yasuo_' + short)
        duration = anim.get_editor_property('sequence_length')
        bone_samples = {}
        for bone in ('Pelvis', 'L_Hand'):
            poses = []
            for time in (0, duration / 4, duration / 2):
                pose = unreal.AnimationLibrary.get_bone_pose_for_time(anim, bone, time, False)
                t, q = pose.translation, pose.rotation
                poses.append([t.x, t.y, t.z, q.x, q.y, q.z, q.w])
            bone_samples[bone] = poses
        report['samples'][short] = bone_samples
        assert any(abs(poses[i][j] - poses[0][j]) > 0.001
                   for poses in bone_samples.values() for i in (1, 2) for j in range(7)), (short, bone_samples)
    assert not any('loadscreen' in p.lower() for p in report['textures'])
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['traceback'] = traceback.format_exc()
    unreal.log_error(report['traceback'])
finally:
    out.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('YASUO_VERIFY_REPORT=' + str(out))
