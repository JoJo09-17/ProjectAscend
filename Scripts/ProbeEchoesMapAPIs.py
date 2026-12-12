import json
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
save=root/'Saved/EchoesMaps';save.mkdir(parents=True,exist_ok=True)
# Original Unity axes: x=1, y=2, z=3. UnityPy OBJ exporter reflects X.
obj=save/'coordinate_basis.obj'
obj.write_text('o Basis\nv 0 0 0\nv -1 0 0\nv 0 2 0\nv 0 0 3\nf 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n')
task=unreal.AssetImportTask()
for k,v in dict(filename=str(obj),destination_path='/Game/ArtAsset/EchoesDemo/Maps/Probe',destination_name='SM_Basis',automated=True,save=False).items():task.set_editor_property(k,v)
opt=unreal.FbxImportUI()
for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False).items():opt.set_editor_property(k,v)
for k,v in dict(combine_meshes=True,import_uniform_scale=100.0,convert_scene=True,convert_scene_unit=False,auto_generate_collision=False,generate_lightmap_u_vs=False,remove_degenerates=False).items():opt.static_mesh_import_data.set_editor_property(k,v)
task.set_editor_property('options',opt);task.set_editor_property('factory',unreal.FbxFactory())
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh=unreal.load_asset(task.imported_object_paths[0]);box=mesh.get_bounding_box()
report={'basis_bounds':{'min':list(box.min.to_tuple()),'max':list(box.max.to_tuple())},
        'audio_component_methods':[x for x in dir(unreal.AudioComponent) if 'atten' in x or 'sound' in x],
        'level_methods':[x for x in dir(unreal.LevelEditorSubsystem) if 'level' in x or 'game' in x],
        'staticmesh_methods':[x for x in dir(unreal.StaticMesh) if 'description' in x or 'collision' in x]}
unreal.load_module('BinkAudioDecoder')
wave=unreal.load_asset(json.loads((root/'Saved/EchoesImport/active_imported.json').read_text(encoding='utf-8'))[-1]['asset'])
if isinstance(wave,unreal.SoundWave):
    try:report['wave_looping']=wave.get_editor_property('looping')
    except Exception as e:report['wave_looping_error']=str(e)
(save/'api_probe.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
