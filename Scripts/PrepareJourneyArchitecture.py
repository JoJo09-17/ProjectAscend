"""Build Journey-owned architecture with existing textured meshes and baked axes.

The editor's GeometryScripting module is unavailable in this project, so use its
supported StaticMeshEditor merge path. Source assets and existing map actors are
never modified. Temporary merge actors are removed in a finally block.
"""
import json
from pathlib import Path
import unreal

BASE = '/Game/Journey/Tianqiong'
OWNER = 'JourneyArchitecture.v2'
E = unreal.EditorAssetLibrary
A = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
S = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
L = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not L.is_in_play_in_editor()


def bounds_dict(mesh):
    b = mesh.get_bounds()
    return dict(origin=list(b.origin.to_tuple()), extent=list(b.box_extent.to_tuple()),
                dimensions=list((b.box_extent*2).to_tuple()))


def matrix_rotation(rows):
    # Same verified basis convention as EchoesMapCommon.matrix_rotation.
    mat = unreal.Matrix(unreal.Plane(rows[0][0], rows[1][0], rows[2][0], 0),
                        unreal.Plane(rows[0][1], rows[1][1], rows[2][1], 0),
                        unreal.Plane(rows[0][2], rows[1][2], rows[2][2], 0),
                        unreal.Plane(0, 0, 0, 1))
    return mat.rotator()


def merge_owned(name, paths, rotation=None):
    dest = BASE + '/' + name
    if E.does_asset_exist(dest):
        mesh = unreal.load_asset(dest)
        assert E.get_metadata_tag(mesh, 'JourneyArchitectureOwner') == OWNER, dest
        return dict(asset=dest, reused=True, bounds=bounds_dict(mesh))
    rotation = rotation or unreal.Rotator()
    meshes = [unreal.load_asset(path) for path in paths]
    assert all(meshes), paths
    # Common-origin authored pieces must retain their relative registration.
    corners = []
    for mesh in meshes:
        b = mesh.get_bounds()
        for x in (-1, 1):
            for y in (-1, 1):
                for z in (-1, 1):
                    corners.append((b.origin+b.box_extent*unreal.Vector(x,y,z)).rotate(rotation))
    lower = unreal.Vector(*(min(getattr(v,c) for v in corners) for c in ('x','y','z')))
    upper = unreal.Vector(*(max(getattr(v,c) for v in corners) for c in ('x','y','z')))
    offset = unreal.Vector(-(lower.x+upper.x)/2, -(lower.y+upper.y)/2, -lower.z)
    temporary = []
    merged = None
    try:
        for i, mesh in enumerate(meshes):
            actor = A.spawn_actor_from_class(unreal.StaticMeshActor, offset, rotation)
            temporary.append(actor)
            actor.set_actor_label('JourneyArchitecture_MergeTemporary_' + str(i))
            actor.static_mesh_component.set_static_mesh(mesh)
            actor.static_mesh_component.set_collision_profile_name('NoCollision')
        settings = unreal.MeshMergingSettings()
        for key,value in dict(merge_materials=False, merge_equivalent_materials=False,
                              merge_physics_data=False, pivot_point_at_zero=True,
                              generate_light_map_uv=False, bake_vertex_data_to_mesh=True,
                              use_landscape_culling=False, include_imposters=False).items():
            settings.set_editor_property(key,value)
        options = unreal.MergeStaticMeshActorsOptions()
        # MeshMergeUtilities prepends SM_ to the package's short name.
        options.set_editor_property('base_package_name',BASE+'/'+name.removeprefix('SM_'))
        options.set_editor_property('new_actor_label','JourneyArchitecture_MergedTemporary')
        options.set_editor_property('destroy_source_actors',False)
        options.set_editor_property('spawn_merged_actor',True)
        options.set_editor_property('mesh_merging_settings',settings)
        merged = S.merge_static_mesh_actors(temporary,options)
        assert merged, 'StaticMeshEditor merge failed: '+name
        mesh = merged.static_mesh_component.static_mesh
        assert mesh and mesh.get_path_name().split('.')[0] == dest, str(mesh)
        E.set_metadata_tag(mesh,'JourneyArchitectureOwner',OWNER)
        E.set_metadata_tag(mesh,'JourneyArchitectureSources',json.dumps(paths))
        E.set_metadata_tag(mesh,'JourneyArchitectureUp','+Z; original source materials and UVs retained')
        assert E.save_loaded_asset(mesh,False)
        return dict(asset=dest,reused=False,bounds=bounds_dict(mesh),
                    materials=[s.material_interface.get_path_name() if s.material_interface else None for s in mesh.static_materials],
                    sources=paths,rotation=str(rotation))
    finally:
        if merged:
            A.destroy_actor(merged)
        for actor in temporary:
            A.destroy_actor(actor)


report = {'status':'running','assets':[],'source_assets_modified':False}
report['assets'].append(merge_owned('SM_JourneyCottage',[
    '/Game/MedievalHouse/Meshes/House/SM_Building1_Wall',
    '/Game/MedievalHouse/Meshes/House/SM_Building1_Roof',
    '/Game/MedievalHouse/Meshes/House/SM_Building1_Frame',
    '/Game/MedievalHouse/Meshes/House/SM_Building1_window']))
# Echoes windmills are an entire distant backdrop collection, not a single tower.
# Bake their source -Y up to +Z and retain that fact in the report for placement.
report['assets'].append(merge_owned('SM_JourneyWindmillBackdrop',[
    '/Game/ArtAsset/EchoesDemo/Meshes/SM_SM_AM_C_Windmills_01_09882f5f1db6'],
    matrix_rotation([[1,0,0],[0,0,1],[0,-1,0]])))
report['windmill_limit']='Whole backdrop collection; preserve aspect ratio, do not stretch into one tower.'
report['status']='prepared'
Path(unreal.Paths.project_saved_dir(),'JourneyArchitecturePrepared.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('JOURNEY_ARCHITECTURE_PREPARED '+json.dumps(report,ensure_ascii=False))
