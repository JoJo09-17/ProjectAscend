"""Bake the approved cloud volume once for the distant horizon. Live rendering uses one cube lookup."""
import math
import runpy
from pathlib import Path
import unreal as u

levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
root='/Game/Expedition/Art'
assert not levels.is_in_play_in_editor()
clouds=runpy.run_path(str(Path(__file__).with_name('ExpeditionCloudMaterials.py')))
texture_path=root+'/TC_TianqiongCloudHorizon'
maps=['/Game/Expedition/Maps/L_SkyHarbor']
assert levels.load_level(maps[0])
if not lib.does_asset_exist(texture_path):
    rt=u.new_object(u.TextureRenderTargetCube)
    rt.set_editor_property('size_x',512)
    temp=[]
    try:
        origin=u.Vector(0,0,120000)
        volume=clouds['near_cloud']()
        mesh=u.load_asset('/Engine/BasicShapes/Cube')
        for i in range(13):
            theta=i*.484+math.sin(i)*.10
            position=origin+u.Vector(3300*math.cos(theta),3300*math.sin(theta),150+225*math.sin(i*3.82))
            a=actors.spawn_actor_from_class(u.StaticMeshActor,position)
            temp.append(a);a.static_mesh_component.set_static_mesh(mesh);a.static_mesh_component.set_material(0,volume)
            a.set_actor_scale3d(u.Vector(22,18,8))
        cap=actors.spawn_actor_from_class(u.SceneCaptureCube,origin);temp.append(cap)
        c=cap.get_component_by_class(u.SceneCaptureComponentCube)
        c.set_editor_property('capture_every_frame',False);c.set_editor_property('capture_on_movement',False)
        c.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        for cloud in temp[:-1]:c.show_only_actor_components(cloud)
        c.set_editor_property('texture_target',rt)
        c.capture_scene()
        tex=u.RenderingLibrary.render_target_create_static_texture_cube_editor_only(rt,texture_path,u.TextureCompressionSettings.TC_HDR,u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
        assert tex and lib.save_loaded_asset(tex,False)
    finally:
        for actor in reversed(temp):actors.destroy_actor(actor)
else:tex=u.load_asset(texture_path)
m=clouds['far_cloud'](tex)
for path in maps:
    assert levels.load_level(path)
    if any(a.actor_has_tag('ExpeditionCloudHorizon') for a in actors.get_all_level_actors()):continue
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector())
    a.set_actor_label('远云 · 静态立方体贴图');a.tags=['ExpeditionCloudHorizon']
    a.set_folder_path('Expedition/SkyCity Environment');c=a.static_mesh_component
    c.set_static_mesh(u.load_asset('/Engine/EngineSky/SM_SkySphere'));c.set_material(0,m)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION);c.set_cast_shadow(False)
    c.set_editor_property('translucency_sort_priority',-10)
    a.set_actor_scale3d(u.Vector(180,180,180));assert levels.save_current_level()
assert levels.load_level(maps[0])

