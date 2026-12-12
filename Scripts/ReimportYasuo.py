"""Replace only the Yasuo FBX assets after scale and bind-pose correction."""
import json
from pathlib import Path
import traceback
import unreal

project = Path(unreal.Paths.project_dir())
manifest = json.loads((project / 'ThirdPartyAssets/Yasuo/manifest.json').read_text(encoding='utf-8'))
dest = '/Game/Characters/Yasuo'
report_path = project / 'Saved/YasuoReimportReport.json'
report = {'mesh': None, 'animations': [], 'status': 'started'}
tools = unreal.AssetToolsHelpers.get_asset_tools()

def options(animation=False, skeleton=None):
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

def replace(path, folder, name, ui):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(path))
    task.set_editor_property('destination_path', folder)
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    task.set_editor_property('options', ui)
    tools.import_asset_tasks([task])
    assert task.get_editor_property('imported_object_paths'), name

try:
    clean_skeleton = unreal.load_asset(dest + '/Mesh/SK_Yasuo_CleanSkeleton')
    replace(manifest['mesh'], dest + '/Mesh', 'SK_Yasuo', options(False, clean_skeleton))
    mesh = unreal.load_asset(dest + '/Mesh/SK_Yasuo')
    assert isinstance(mesh, unreal.SkeletalMesh)
    skeleton = mesh.get_editor_property('skeleton')
    if clean_skeleton:
        assert skeleton == clean_skeleton, ('Mesh did not adopt clean skeleton', skeleton)
    report['mesh'] = mesh.get_path_name()
    report['skeleton'] = skeleton.get_path_name()
    ext = mesh.get_bounds().box_extent
    report['bounds'] = [ext.x, ext.y, ext.z]
    for entry in manifest['actions']:
        name = Path(entry['path']).stem.replace('-', 'Neg')
        replace(entry['path'], dest + '/Animations', name, options(True, skeleton))
        anim = unreal.load_asset(dest + '/Animations/' + name)
        assert isinstance(anim, unreal.AnimSequence), name
        assert anim.get_editor_property('skeleton') == skeleton, name
        report['animations'].append(name)
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['traceback'] = traceback.format_exc()
    unreal.log_error(report['traceback'])
finally:
    report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('YASUO_REIMPORT_REPORT=' + str(report_path))
