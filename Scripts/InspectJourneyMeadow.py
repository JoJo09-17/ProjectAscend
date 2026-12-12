"""Read-only palette diagnostics for the Tianqiong meadow art pass."""
import json
from pathlib import Path
import unreal

M = unreal.MaterialEditingLibrary
assets = [
 '/Game/ArtAsset/Scene/SkyIsland/Materials/MI_SkyIsland_Meadow',
 '/Game/ArtAsset/Scene/SkyIsland/Materials/MI_SkyIsland_MeadowCliff',
 '/Game/UltraStylizedGrass/Meshes/GeometryBased/sm_grass_03',
 '/Game/UltraStylizedGrass/Meshes/GeometryBased/sm_grass_01',
 '/Game/ArtAsset/Environment/PainterlyGrass/Meshes/DetailedGrass/SM_Detailed_Short_Grass_03',
 '/Game/ArtAsset/Environment/PainterlyGrass/Meshes/DetailedGrass/SM_Detailed_Wave_Grass_05',
 '/Game/ArtAsset/Environment/PainterlyGrass/Meshes/DetailedGrass/SM_Detailed_Blades_08',
 '/Game/ArtAsset/Scene/SkyIsland/Foliage/SM_SkyGarden_Broadleaf',
 '/Game/ArtAsset/Environment/PainterlyGrass/Materials/Masters/M_Pampas_Ground',
]
report = {}
for path in assets:
 obj = unreal.load_asset(path)
 if not obj: continue
 row = {'type':obj.get_class().get_name()}
 if isinstance(obj, unreal.StaticMesh):
  row['bounds'] = str(obj.get_bounds())
  row['materials'] = [s.material_interface.get_path_name() if s.material_interface else None for s in obj.static_materials]
  row['verts'] = obj.get_num_vertices(0)
  assets.extend(p for p in row['materials'] if p and p not in assets)
 else:
  if isinstance(obj, unreal.MaterialInstanceConstant):
   row['parent'] = obj.parent.get_path_name()
   assets.extend([row['parent']] if row['parent'] not in assets else [])
   row['scalars'] = {str(n):M.get_material_instance_scalar_parameter_value(obj,n) for n in M.get_scalar_parameter_names(obj)}
   row['vectors'] = {str(n):str(M.get_material_instance_vector_parameter_value(obj,n)) for n in M.get_vector_parameter_names(obj)}
  elif isinstance(obj, unreal.Material):
   row['shading'] = str(obj.get_editor_property('shading_model'))
   row['two_sided'] = obj.get_editor_property('two_sided')
   row['customs'] = [str(n.get_editor_property('code')) for n in unreal.ObjectIterator(unreal.MaterialExpressionCustom) if n.get_outer()==obj]
 report[path] = row
Path(unreal.Paths.project_saved_dir(),'JourneyMeadowAssets.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('JOURNEY_MEADOW_INSPECTED')
