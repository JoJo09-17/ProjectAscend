import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve()
palette=json.loads((root/'ThirdPartyAssets/EchoesDemo/Scenes/foliage_tint_preview.json').read_text())
edit=unreal.MaterialEditingLibrary;lib=unreal.EditorAssetLibrary
for mid,row in palette.items():
    if not row['has_source_green_albedo_tint']:continue
    mat=unreal.load_asset('/Game/ArtAsset/EchoesDemo/Maps/Support/M_Masked_'+mid[:12]);assert mat
    if lib.get_metadata_tag(mat,'EchoesSourcePalettePreview')==row['candidate_property']:continue
    mul=edit.get_material_property_input_node(mat,unreal.MaterialProperty.MP_BASE_COLOR)
    assert isinstance(mul,unreal.MaterialExpressionMultiply)
    color=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-500,320)
    color.set_editor_property('constant',unreal.LinearColor(*row['candidate_color']))
    assert edit.connect_material_expressions(color,'',mul,'B')
    lib.set_metadata_tag(mat,'EchoesSourcePalettePreview',row['candidate_property'])
    edit.recompile_material(mat);assert lib.save_loaded_asset(mat,False)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world=editor.get_editor_world();assert world.get_name()=='L_Echoes_AssetShowcase'
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if a.get_actor_label()=='Overview_Camera':
        eye=unreal.Vector(4700,-7500,6500);rot=unreal.MathLibrary.find_look_at_rotation(eye,unreal.Vector(4700,1000,150))
        a.set_actor_location(eye,False,False);a.set_actor_rotation(rot,False)
        editor.set_level_viewport_camera_info(eye,rot)
    if a.get_actor_label()=='Preview_Sky':a.light_component.recapture_sky()
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ArtAsset/EchoesDemo/Maps/L_Echoes_AssetShowcase')
