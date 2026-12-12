"""Read-only source bounds, material and geometry-library inspection."""
import json
from pathlib import Path
import unreal

report = {}
for name in ['SM_Building1_Wall', 'SM_Building1_Roof', 'SM_Building1_Frame', 'SM_Building1_window']:
    obj = unreal.load_asset('/Game/MedievalHouse/Meshes/House/' + name)
    report[name] = {'bounds': str(obj.get_bounds()), 'materials': [s.material_interface.get_path_name() if s.material_interface else None for s in obj.static_materials], 'lods':obj.get_num_lods()}
bp = unreal.load_asset('/Game/MedievalHouse/Blueprint/BP_Buildings')
report['bp'] = str(bp)
report['merge_docs'] = unreal.StaticMeshEditorSubsystem.merge_static_mesh_actors.__doc__
report['merge_option_docs'] = unreal.MergeStaticMeshActorsOptions.__doc__ if hasattr(unreal,'MergeStaticMeshActorsOptions') else str([n for n in dir(unreal) if 'MergeStaticMesh' in n])
report['merge_settings_docs'] = unreal.MeshMergingSettings.__doc__
for name in ['GeometryScript_AssetUtils', 'GeometryScript_MeshTransforms', 'GeometryScript_MeshQueries', 'GeometryScript_MeshEdits', 'GeometryScript_Materials', 'DynamicMesh']:
    cls = getattr(unreal, name, None)
    report[name] = str(cls)
    if cls:
        for fn in ['copy_mesh_from_static_mesh_v2','copy_mesh_to_static_mesh','append_mesh_with_materials','get_mesh_bounding_box','get_num_uv_sets','get_triangle_count']:
            if hasattr(cls,fn): report[name+'_'+fn] = getattr(cls,fn).__doc__
Path(unreal.Paths.project_saved_dir(),'JourneyArchitectureSources.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(report,ensure_ascii=False))
