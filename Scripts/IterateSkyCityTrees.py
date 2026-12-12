"""Expand the current editable nature palette using complete, material-bound tree assets."""
import json, unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
api=unreal.AscendCompositionEditorLibrary
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
assert levels.load_level('/Game/Maps/SkyCity/L_SkyCity')
director=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendSkyCityDungeon))
if not director.get_editor_property('rooms'): director.build_preview()
target=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendCompositionActor) and a.actor_has_tag('AscendComposition_SkyCity_v1'))
preset=target.get_editor_property('preset')
out=root/'Saved/Composition/SkyCity'
if not (out/'BeforeTreeExpansion.json').exists():
    assert api.export_json(target,str(out/'BeforeTreeExpansion.json')) is not None
fir=lib.load_asset('/Game/ArtAsset/Scene/SkyIsland/Foliage/SM_SkyGarden_Fir')
for row in json.loads((root/'Content/ArtAsset/Scene/SkyIsland/Source/CompositionTrees/manifest.json').read_text()):
    dest='/Game/Composition/SkyCity/Meshes/'+row['name']
    mesh=lib.load_asset(dest) if lib.does_asset_exist(dest) else None
    if not mesh:
        task=unreal.AssetImportTask()
        for k,v in dict(filename=row['file'],destination_path='/Game/Composition/SkyCity/Meshes',destination_name=row['name'],automated=True,replace_existing=False,save=False).items(): task.set_editor_property(k,v)
        opt=unreal.FbxImportUI()
        for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,import_mesh=True,import_animations=False,import_materials=False,import_textures=False).items():opt.set_editor_property(k,v)
        for k,v in dict(combine_meshes=True,import_uniform_scale=100.,convert_scene=True,auto_generate_collision=False,generate_lightmap_u_vs=False,normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():opt.static_mesh_import_data.set_editor_property(k,v)
        task.options=opt;task.factory=unreal.FbxFactory()
        tools.import_asset_tasks([task]);mesh=lib.load_asset(dest)
        assert mesh,dest
        for i,slot in enumerate(mesh.static_materials):
            mesh.set_material(i,fir.get_material(i))
        lib.set_metadata_tag(mesh,'CompositionTreeSources',';'.join(row['source_files']))
        assert lib.save_loaded_asset(mesh,False)
    assert len(mesh.static_materials)==2 and all(s.material_interface for s in mesh.static_materials)
specs=[('TreeOldOak','老橡树','/Game/ArtAsset/Scene/SkyIsland/Foliage/SM_SkyGarden_OldOak',.24,1),
       ('TreeFirB','针叶树 · 中型','/Game/Composition/SkyCity/Meshes/SM_Composition_FirB',.36,2),
       ('TreeFirC','针叶树 · 幼树','/Game/Composition/SkyCity/Meshes/SM_Composition_FirC',.40,3)]
entries=list(preset.get_editor_property('entries'))
for key,label,path,scale,count in specs:
    prop_path='/Game/Composition/SkyCity/Props/DA_Prop_'+key
    prop=lib.load_asset(prop_path) if lib.does_asset_exist(prop_path) else None
    if not prop:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.AscendCompositionProp)
        prop=tools.create_asset('DA_Prop_'+key,'/Game/Composition/SkyCity/Props',unreal.AscendCompositionProp,factory)
    mesh=lib.load_asset(path)
    for k,v in dict(display_name=label,mesh=mesh,mesh_scale=scale,material_overrides=[s.material_interface for s in mesh.static_materials],allow_random_scale=True,min_scale=.88,max_scale=1.12,enable_collision=False).items():prop.set_editor_property(k,v)
    assert lib.save_loaded_asset(prop,False)
    entry=next((e for e in entries if e.get_editor_property('prop')==prop),None)
    if entry is None:
        entry=unreal.AscendCompositionEntry();entries.append(entry)
    for k,v in dict(prop=prop,enabled=True,count=count,place=unreal.AscendCompositionPlace.FLOOR,max_layer=1,allow_support=False).items():entry.set_editor_property(k,v)
for e in entries:
    name=e.get_editor_property('prop').get_name()
    if name=='DA_Prop_TreeBroadleaf':e.set_editor_property('count',2)
    if name=='DA_Prop_TreeFir':e.set_editor_property('count',1)
    if any(n in name for n in ('Grass','Shrub')):e.set_editor_property('enabled',False)
preset.set_editor_property('entries',entries)
assert lib.save_loaded_asset(preset,False)
target.modify()
box=target.get_editor_property('range')
extent=box.get_unscaled_box_extent()
box.set_box_extent(unreal.Vector(max(extent.x,1000),max(extent.y,1000),extent.z))
results=[]
for seed in (20261017,42,184206):
    target.set_editor_property('seed',seed)
    message=api.generate(target)
    record=target.get_editor_property('records')[target.get_editor_property('active_record')]
    items=record.get_editor_property('items')
    counts={}
    for item in items:
        name=item.get_editor_property('prop').get_name();counts[name]=counts.get(name,0)+1
        assert not any(x in name for x in ('Grass','Shrub'))
        assert all(item.get_editor_property('material_overrides'))
    results.append(dict(seed=seed,index=target.get_editor_property('active_record'),placed=len(items),requested=record.get_editor_property('requested'),counts=counts,message=str(message)))
best=max(results,key=lambda r:(len(r['counts']),r['placed']))
assert api.select_record(target,best['index'])
target.set_editor_property('seed',best['seed'])
assert api.export_json(target,str(out/'ExpandedTrees.json')) is not None
center=target.get_actor_location()
editor.set_level_viewport_camera_info(center+unreal.Vector(2200,-2600,2000),unreal.Rotator(pitch=-30,yaw=130,roll=0))
actors.set_selected_level_actors([target])
assert unreal.EditorLoadingAndSavingUtils.save_map(editor.get_editor_world(),'/Game/Maps/SkyCity/L_SkyCity')
(out/'tree_expansion.json').write_text(json.dumps(dict(runs=results,selected=best),indent=2),encoding='utf-8')
api.open_workbench()
print('TREE_EXPANSION',json.dumps(results))
