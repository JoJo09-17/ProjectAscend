"""Own-map scenery pass: readable painted trails, arrival vista and travel-station props."""
import unreal
L=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
A=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
E=unreal.EditorAssetLibrary
M=unreal.MaterialEditingLibrary
assert not L.is_in_play_in_editor()
folder='/Game/Journey/Tianqiong'
path=folder+'/MI_JourneyTrail'
if not E.does_asset_exist(path):
 material=unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_JourneyTrail',folder,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
 M.set_material_instance_parent(material,unreal.load_asset('/Game/Roguelike/Elements/Presentation/M_TravelPaintedStone'))
 M.set_material_instance_vector_parameter_value(material,'Tint',unreal.LinearColor(.25,.225,.16,1))
 assert E.save_loaded_asset(material,False)
material=unreal.load_asset(path)
terrain=unreal.load_asset(folder+'/DA_TianqiongTerrain')
style=terrain.get_editor_property('palette')
bridge_path=folder+'/SM_JourneyBridge'
if not E.does_asset_exist(bridge_path):
 bridge=E.duplicate_asset('/Game/ArtAsset/Scene/Architecture/SM_SkyCity_Bridge',bridge_path)
 assert bridge
 for index,slot in enumerate(bridge.get_editor_property('static_materials')):
  name=str(slot.get_editor_property('material_slot_name'))
  painted=unreal.load_asset('/Game/Roguelike/Elements/Presentation/MI_TravelDais_'+name)
  if not painted: painted=unreal.load_asset('/Game/Roguelike/Elements/Presentation/MI_TravelDais_Stone')
  bridge.set_material(index,painted)
 assert E.save_loaded_asset(bridge,False)
if style.get_editor_property('bridge_mesh').get_name()=='SM_SkyCity_Bridge':
 style.set_editor_property('bridge_mesh',unreal.load_asset(bridge_path))
 terrain.set_editor_property('palette',style)
 assert E.save_loaded_asset(terrain,False)
if style.get_editor_property('path_material').get_name()=='MI_SkyIsland_Path':
 style.set_editor_property('path_material',material)
 terrain.set_editor_property('palette',style)
 assert E.save_loaded_asset(terrain,False)
definition=unreal.load_asset(folder+'/DA_TianqiongJourney')
point=definition.get_editor_property('descent_arrival_point')
if point.get_editor_property('location').length()<1:
 point.set_editor_property('location',unreal.Vector(3500,0,0))
 definition.set_editor_property('descent_arrival_point',point)
 assert E.save_loaded_asset(definition,False)
assert L.load_level('/Game/Maps/Journey/L_Tianqiong')
actors=A.get_all_level_actors()
ground=next(a for a in actors if isinstance(a,unreal.AscendJourneyTerrain))
props=[('Journey_StationLodge','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(-2300,-2300),(1600,1500,2100),35),
('Journey_StationBench','/Game/ArtAsset/EchoesDemo/Meshes/SM_Bench_A_b5250cc44f4f',(-400,-1300),(240,100,120),20),
('Journey_StationCart','/Game/ArtAsset/EchoesDemo/Meshes/SM_Cart_1_LOD0_b051a4c1f2a7',(-2100,500),(300,180,210),110),
('Journey_StationSign','/Game/MedievalHouse/Meshes/SM_RoadSign',(1400,-1100),(200,100,280),60),
('Journey_LookoutLodge','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(47000,-4100),(1000,950,1500),25),
('Journey_LookoutBench','/Game/ArtAsset/EchoesDemo/Meshes/SM_Bench_A_b5250cc44f4f',(48500,-3500),(240,100,120),20),
('Journey_StationEntryLodge','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(-1100,-1250),(900,800,1300),35),
('Journey_VillageRoadHouseWest','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(14200,5350),(950,800,1250),180),
('Journey_VillageRoadHouseSouth','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(15400,2650),(950,800,1250),0),
('Journey_VillageRoadHouseEast','/Game/ArtAsset/EchoesDemo/Meshes/SM_Fulgur_House_C_91a625200225',(16600,5550),(950,800,1250),180),
('Journey_VillageRoadWindmill','/Game/ArtAsset/EchoesDemo/Meshes/SM_SM_AM_C_Windmills_01_09882f5f1db6',(17000,6200),(1800,1700,2500),120)]
for label,path,xy,size,yaw in props:
 existing=next((a for a in actors if a.get_actor_label()==label),None)
 if not terrain.get_editor_property('generate_architecture') and any(word in label for word in ('Lodge','House','Windmill')):
  if existing and existing.actor_has_tag('TianqiongProps.v1'):
   existing.static_mesh_component.set_visibility(False)
   existing.static_mesh_component.set_hidden_in_game(True)
  continue
 if existing and existing.actor_has_tag('TianqiongProps.v1'): continue
 mesh=unreal.load_asset(path); assert mesh,path
 actor=existing or A.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector())
 actor.set_actor_label(label); actor.tags=[unreal.Name('TianqiongJourney.v1')]
 actor.static_mesh_component.set_static_mesh(mesh)
 actor.static_mesh_component.set_collision_profile_name('NoCollision')
 bounds=mesh.get_bounds(); native=bounds.box_extent*2
 scale=unreal.Vector(size[0]/native.x,size[1]/native.y,size[2]/native.z)
 rotation=unreal.Rotator(0,yaw,0)
 center=ground.get_ground_location(unreal.Vector(*xy,0))+unreal.Vector(0,0,size[2]/2)
 actor.set_actor_transform(unreal.Transform(location=center-(bounds.origin*scale).rotate(rotation),rotation=rotation,scale=scale),False,True)
 actor.tags=list(actor.tags)+[unreal.Name('TianqiongProps.v1')]
assert L.save_current_level()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
unreal.log('JOURNEY_PRESENTATION_POLISHED')
