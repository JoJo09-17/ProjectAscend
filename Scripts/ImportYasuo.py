"""Import the Blender Yasuo export into isolated Unreal content folders."""
import json
from pathlib import Path
import traceback
import unreal

project = Path(unreal.Paths.project_dir())
manifest = json.loads((project / 'ThirdPartyAssets/Yasuo/manifest.json').read_text(encoding='utf-8'))
dest = '/Game/Characters/Yasuo'
report_path = project / 'Saved/YasuoImportReport.json'
report = {'mesh': None, 'skeleton': None, 'textures': [], 'animations': [], 'warnings': []}
tools = unreal.AssetToolsHelpers.get_asset_tools()

def import_file(path, folder, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(path))
    task.set_editor_property('destination_path', folder)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', False)
    task.set_editor_property('save', True)
    if options:
        task.set_editor_property('options', options)
    tools.import_asset_tasks([task])
    return list(task.get_editor_property('imported_object_paths'))

def fbx_options(animation=False, skeleton=None):
    ui = unreal.FbxImportUI()
    ui.set_editor_property('automated_import_should_detect_type', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION if animation else unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property('import_as_skeletal', not animation)
    ui.set_editor_property('import_mesh', not animation)
    ui.set_editor_property('import_animations', animation)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('create_physics_asset', False)
    if skeleton:
        ui.set_editor_property('skeleton', skeleton)
    return ui

try:
    mesh = unreal.load_asset(dest + '/Mesh/SK_Yasuo')
    if not mesh:
        mesh_paths = import_file(manifest['mesh'], dest + '/Mesh', 'SK_Yasuo', fbx_options())
        meshes = [unreal.load_asset(p) for p in mesh_paths if isinstance(unreal.load_asset(p), unreal.SkeletalMesh)]
        assert len(meshes) == 1, ('Skeletal mesh import failed', mesh_paths)
        mesh = meshes[0]
    assert isinstance(mesh, unreal.SkeletalMesh)
    skeleton = mesh.get_editor_property('skeleton')
    assert skeleton, 'Imported mesh has no skeleton'
    report['mesh'] = mesh.get_path_name()
    report['skeleton'] = skeleton.get_path_name()
    unreal.log('YASUO_MESH_IMPORTED ' + mesh.get_path_name())

    for entry in manifest['textures']:
        filename = Path(entry['path'])
        name = 'T_' + filename.stem.replace('yasuo_', 'Yasuo_')
        texture = unreal.load_asset(dest + '/Textures/' + name)
        if not texture:
            paths = import_file(filename, dest + '/Textures', name)
            tex = [unreal.load_asset(p) for p in paths if isinstance(unreal.load_asset(p), unreal.Texture2D)]
            assert len(tex) == 1, ('Texture import failed', str(filename), paths)
            texture = tex[0]
        report['textures'].append(texture.get_path_name())
    unreal.log('YASUO_TEXTURES_IMPORTED ' + str(len(report['textures'])))

    for entry in manifest['actions']:
        path = Path(entry['path'])
        name = path.stem.replace('-', 'Neg')
        anim = unreal.load_asset(dest + '/Animations/' + name)
        if not anim:
            paths = import_file(path, dest + '/Animations', name, fbx_options(True, skeleton))
            animations = [unreal.load_asset(p) for p in paths if isinstance(unreal.load_asset(p), unreal.AnimSequence)]
            assert len(animations) == 1, ('Animation import failed', name, paths)
            anim = animations[0]
        assert isinstance(anim, unreal.AnimSequence)
        assert anim.get_editor_property('skeleton') == skeleton, name
        report['animations'].append(anim.get_path_name())
    unreal.log('YASUO_ANIMATIONS_IMPORTED ' + str(len(report['animations'])))
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['traceback'] = traceback.format_exc()
    unreal.log_error(report['traceback'])
finally:
    report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
    unreal.log('YASUO_IMPORT_REPORT ' + str(report_path))
