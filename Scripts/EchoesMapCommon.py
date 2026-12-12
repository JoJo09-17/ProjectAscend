"""Shared UE-only helpers for the two isolated Echoes reconstruction maps."""
import json, math, re
from pathlib import Path
import unreal
ROOT=Path(unreal.Paths.project_dir()).resolve()
SAVE=ROOT/'Saved/EchoesMaps'; SAVE.mkdir(parents=True,exist_ok=True)
SOURCE=ROOT/'ThirdPartyAssets/EchoesDemo'
DEST='/Game/ArtAsset/EchoesDemo/Maps'
OWNER='EchoesMaps_v1'
lib=unreal.EditorAssetLibrary
assets=unreal.AssetToolsHelpers.get_asset_tools()
edit=unreal.MaterialEditingLibrary
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

def begin_map(name):
    path=DEST+'/'+name
    if lib.does_asset_exist(path):
        assert levels.load_level(path)
        world=editor.get_editor_world()
        assert lib.get_metadata_tag(world,'EchoesMapOwner')==OWNER, 'Existing map is not owned by this builder'
        for actor in actors.get_all_level_actors():
            if actor.get_class().get_name() not in ('WorldSettings','Brush','DefaultPhysicsVolume'):
                actors.destroy_actor(actor)
    else:
        assert levels.new_level(path,False), 'Could not create '+path
        world=editor.get_editor_world()
    lib.set_metadata_tag(world,'EchoesMapOwner',OWNER)
    world.get_world_settings().set_editor_property('default_game_mode',unreal.GameModeBase.static_class())
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,path)
    return world,path

def spawn(cls,label,location=(0,0,0),rotation=None,folder='Setup'):
    actor=actors.spawn_actor_from_class(cls,unreal.Vector(*location),rotation or unreal.Rotator())
    assert actor,label
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    actor.tags=[unreal.Name(OWNER)]
    return actor

def mesh_actor(mesh,label,location=(0,0,0),scale=(1,1,1),rotation=None,material=None,folder='Display',collision=False):
    actor=spawn(unreal.StaticMeshActor,label,location,rotation,folder)
    comp=actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(mesh) if isinstance(mesh,str) else mesh)
    assert comp.static_mesh
    actor.set_actor_scale3d(unreal.Vector(*scale))
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS if collision else unreal.CollisionEnabled.NO_COLLISION)
    if material:comp.set_material(0,material)
    return actor

def cube(label,location,size,material,folder='Gallery/Structure',collision=False):
    return mesh_actor('/Engine/BasicShapes/Cube',label,location,tuple(s/100 for s in size),material=material,folder=folder,collision=collision)

def solid_material(name,color,unlit=False):
    path=DEST+'/Support/'+name
    if lib.does_asset_exist(path):return lib.load_asset(path)
    mat=assets.create_asset(name,DEST+'/Support',unreal.Material,unreal.MaterialFactoryNew())
    if unlit:mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    node=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-250,0)
    node.set_editor_property('constant',unreal.LinearColor(*color,1))
    assert edit.connect_material_property(node,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR if unlit else unreal.MaterialProperty.MP_BASE_COLOR)
    if not unlit:
        rough=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-250,200);rough.set_editor_property('r',.75)
        assert edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    lib.set_metadata_tag(mat,'EchoesMapOwner',OWNER)
    edit.recompile_material(mat);assert lib.save_loaded_asset(mat,False)
    return mat

def image_material(name,texture,unlit=True):
    path=DEST+'/Support/'+name
    if lib.does_asset_exist(path):return lib.load_asset(path)
    mat=assets.create_asset(name,DEST+'/Support',unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    if unlit:mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    node=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-400,0)
    node.set_editor_property('texture',texture)
    if unlit:
        bg=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,230)
        bg.set_editor_property('constant',unreal.LinearColor(.015,.025,.04,1))
        blend=edit.create_material_expression(mat,unreal.MaterialExpressionLinearInterpolate,-100,0)
        assert edit.connect_material_expressions(bg,'',blend,'A')
        assert edit.connect_material_expressions(node,'RGB',blend,'B')
        assert edit.connect_material_expressions(node,'A',blend,'Alpha')
        assert edit.connect_material_property(blend,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:assert edit.connect_material_property(node,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    lib.set_metadata_tag(mat,'EchoesMapOwner',OWNER)
    edit.recompile_material(mat);assert lib.save_loaded_asset(mat,False)
    return mat

def text(label,words,location,size=35,color=(220,235,246),yaw=-90,folder='Gallery/Labels'):
    actor=spawn(unreal.TextRenderActor,label,location,unreal.Rotator(pitch=0,yaw=yaw,roll=0),folder)
    comp=actor.get_component_by_class(unreal.TextRenderComponent)
    comp.set_text(words);comp.set_world_size(size)
    comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_text_render_color(unreal.Color(*color,255))
    return actor

def matrix_rotation(rows):
    # Input is a column-vector 3x3 rotation. UE FMatrix stores basis as rows.
    mat=unreal.Matrix(unreal.Plane(rows[0][0],rows[1][0],rows[2][0],0),
                      unreal.Plane(rows[0][1],rows[1][1],rows[2][1],0),
                      unreal.Plane(rows[0][2],rows[1][2],rows[2][2],0),unreal.Plane(0,0,0,1))
    return mat.rotator()

def setup_view(world,look_at,eye,start,sun_yaw=-35):
    binding=json.loads((SOURCE/'Scenes/ProjectLightingBinding.json').read_text())
    lighting=spawn(unreal.load_class(None,binding['class']),'Project_LevelVisuals',
                   binding['location'],unreal.Rotator(**binding['rotation']),'Setup/Lighting')
    lighting.set_actor_scale3d(unreal.Vector(*binding['scale']))
    lighting.set_editor_property('da_list',[unreal.load_asset(p) for p in binding['presets']])
    assert lighting.set_time_index(binding['time_index'])
    rot=unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*look_at))
    camera=spawn(unreal.CameraActor,'Overview_Camera',eye,rot,'Setup/Cameras')
    camera.camera_component.set_editor_property('field_of_view',65)
    player_rot=unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*start),unreal.Vector(*look_at))
    spawn(unreal.PlayerStart,'Fly_Viewer_Start',start,player_rot,'Setup')
    editor.set_level_viewport_camera_info(unreal.Vector(*eye),rot)
    return camera

def save_map(world,path,report):
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,path)
    report['map']=path
    report['actor_count']=len(actors.get_all_level_actors())
    (SAVE/(path.rsplit('/',1)[-1]+'.json')).write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.log('ECHOES_MAP_SAVED '+path+' actors '+str(report['actor_count']))



