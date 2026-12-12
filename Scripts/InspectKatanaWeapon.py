"""Read-only inventory of the currently equipped Saber weapon and Katana meshes."""
import json
from pathlib import Path
import unreal

source = '/Game/ArtAsset/Animations/Katana_Animations'
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert profile


def transform(value):
    rotation = value.rotation.rotator()
    return {'location': [value.translation.x, value.translation.y, value.translation.z],
            'rotation': [rotation.pitch, rotation.yaw, rotation.roll],
            'scale': [value.scale3d.x, value.scale3d.y, value.scale3d.z]}


def attachment(item):
    mesh = item.get_editor_property('static_mesh') or item.get_editor_property('skeletal_mesh')
    return {'mesh': mesh.get_path_name() if mesh else None,
            'bone': str(item.get_editor_property('bone')),
            'offset': transform(item.get_editor_property('offset'))}


report = {'profile': profile.get_path_name(),
          'profile_attachments': [attachment(item) for item in profile.get_editor_property('weapon_attachments')],
          'blade_base_offset': str(profile.get_editor_property('blade_base_offset')),
          'blade_rotation': str(profile.get_editor_property('blade_rotation')),
          'blade_length': profile.get_editor_property('blade_length'),
          'meshes': {}, 'preview_attachments': {}}
for name in ('Katana_sword', 'Katana_sheath'):
    path = source + '/Demo/Mannequin_UE4/Character/Mesh/' + name
    mesh = unreal.load_asset(path)
    assert mesh, path
    bounds = mesh.get_bounds()
    report['meshes'][name] = {'path': mesh.get_path_name(), 'class': mesh.get_class().get_name(),
                              'bounds_origin': str(bounds.origin), 'bounds_extent': str(bounds.box_extent)}
for path in [source + '/Demo/Mannequin_UE4/Character/Mesh/SK_Mannequin',
             source + '/Demo/Mannequins/Meshes/SKM_Manny',
             source + '/Demo/Mannequins/Meshes/SKM_Manny_Simple']:
    mesh = unreal.load_asset(path)
    assert mesh
    report['preview_attachments'][path] = [attachment(item)
                                           for item in unreal.AscendMeleeEditorLibrary.get_preview_weapon_attachments(mesh)]
    component = unreal.new_object(unreal.SkeletalMeshComponent)
    component.set_skeletal_mesh_asset(mesh)
    report['preview_attachments'][path + ':bones'] = {
        name: {'bone_index': component.get_bone_index(name),
               'socket': component.does_socket_exist(name)}
        for name in ('Katana_weapon_01', 'Katana_sheath_01', 'hand_r', 'pelvis', 'spine_01')}
target = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
component = unreal.new_object(unreal.SkeletalMeshComponent)
component.set_skeletal_mesh_asset(target)
report['target_bones'] = {name: {'bone_index': component.get_bone_index(name), 'socket': component.does_socket_exist(name)}
                          for name in ('Katana_weapon_01', 'Katana_sheath_01', 'hand_r', 'pelvis', 'spine_01')}
Path(unreal.Paths.project_saved_dir(), 'KatanaWeaponInspection.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
unreal.log('KATANA_WEAPON_INSPECTED')
