"""Correct grass classification and the Day DA's far-field Lumen sampling quality.

Far-field stabilization also uses DefaultEngine.ini and the foliage-only continuous
indirect response in the engine's JoJoToonEnvironment.ush shader.
"""
import shutil
from pathlib import Path
import unreal

PATHS = ['/Game/ArtAsset/Scene/SkyIsland/Materials/M_SkyIsland_UltraGrassRVT',
         '/Game/ArtAsset/Scene/SkyIsland/Materials/M_SkyIsland_PainterlyGrassRVT']
edit=unreal.MaterialEditingLibrary
root=Path(unreal.Paths.project_dir()).resolve()
backup=root/'Saved/Backups/GrassLumenClassification';backup.mkdir(parents=True,exist_ok=True)
for path in PATHS:
 material=unreal.load_asset(path)
 assert material and material.get_editor_property('two_sided')
 assert unreal.EditorAssetLibrary.save_loaded_asset(material,False)
 disk=root/('Content/'+path.removeprefix('/Game/')+'.uasset')
 destination=backup/disk.name
 if not destination.exists():shutil.copy2(disk,destination)
 preserved={p:edit.get_material_property_input_node(material,p) for p in [unreal.MaterialProperty.MP_BASE_COLOR,unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET,unreal.MaterialProperty.MP_NORMAL,unreal.MaterialProperty.MP_ROUGHNESS,unreal.MaterialProperty.MP_SPECULAR,unreal.MaterialProperty.MP_OPACITY_MASK]}
 with unreal.ScopedEditorTransaction('Fix grass Lumen foliage classification'):
  material.modify()
  material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
  # UltraGrass had no transmission in Default Lit. Keep it zero explicitly.
  if not edit.get_material_property_input_node(material,unreal.MaterialProperty.MP_SUBSURFACE_COLOR):
   node=edit.create_material_expression(material,unreal.MaterialExpressionConstant3Vector,-800,1500)
   node.set_editor_property('constant',unreal.LinearColor(0,0,0,1))
   node.set_editor_property('desc','Preserve original grass without added backlight transmission')
   assert edit.connect_material_property(node,'',unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
  for prop,node in preserved.items():assert edit.get_material_property_input_node(material,prop)==node
  edit.recompile_material(material)
  assert unreal.EditorAssetLibrary.save_loaded_asset(material,False)
 print('GRASS_FOLIAGE_CLASSIFICATION_FIXED',path)

day = unreal.load_asset('/Game/LevelPrototyping/Blueprints/DA_Lighting_Day')
assert day
post = day.get_editor_property('post_process')
settings = post.get_editor_property('settings')
settings.set_editor_property('override_lumen_final_gather_quality', True)
settings.set_editor_property('lumen_final_gather_quality', 4.0)
post.set_editor_property('settings', settings)
assert unreal.EditorAssetLibrary.save_loaded_asset(day, False)
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
 if isinstance(actor, unreal.AscendLevelVisuals) and actor.da_list[actor.time_index] == day:
  assert actor.apply_lighting()
print('DAY_FAR_GRASS_GATHER_QUALITY_SAVED')
