"""Import split characters with local skeletons and explicit material assignments."""
import json
import traceback
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir())
manifest=json.loads((ROOT/'ThirdPartyAssets/AnimeGoat/manifest.json').read_text())
assert len(manifest)==6
assets=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.EditorAssetLibrary
edit=unreal.MaterialEditingLibrary
report={'characters':[]}
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')

def import_asset(filename,folder,name,options=None):
    task=unreal.AssetImportTask()
    for k,v in dict(filename=filename,destination_path=folder,destination_name=name,
                    automated=True,replace_existing=bool(options),save=True).items():task.set_editor_property(k,v)
    if options:
        task.set_editor_property('options',options)
        task.set_editor_property('factory',unreal.FbxFactory())
    assets.import_asset_tasks([task])
    return [unreal.load_asset(p) for p in task.get_editor_property('imported_object_paths')]

try:
    for ch in manifest:
        dest='/Game/ArtAsset/Character/'+ch['name']
        mats={}
        for md in ch['materials']:
            tex=None
            if md['texture']:
                tn=Path(md['texture']).stem
                tex=unreal.load_asset(dest+'/Textures/'+tn)
                if not tex:
                    ts=import_asset(md['texture'],dest+'/Textures',tn)
                    tex=next(t for t in ts if isinstance(t,unreal.Texture2D))
            mat=unreal.load_asset(dest+'/Materials/'+md['name'])
            if not mat:
                mat=assets.create_asset(md['name'],dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
                mat.set_editor_property('two_sided',True)
                if tex:
                    node=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-400,0)
                    node.set_editor_property('texture',tex)
                    edit.connect_material_property(node,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
                else:
                    node=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,0)
                    node.set_editor_property('constant',unreal.LinearColor(*md['color']))
                    edit.connect_material_property(node,'',unreal.MaterialProperty.MP_BASE_COLOR)
                rough=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-400,220)
                rough.set_editor_property('r',.65)
                edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
                edit.recompile_material(mat)
                assert lib.save_loaded_asset(mat,False)
            mats[md['name']]=mat
        mesh=unreal.load_asset(dest+'/Mesh/SK_'+ch['name'])
        if mesh and (not mesh.get_editor_property('skeleton') or not mesh.get_editor_property('physics_asset')):
            # Repair only this task's incomplete import; reimport does not recreate missing physics assets.
            assert lib.delete_asset(mesh.get_path_name())
            mesh=None
        if not mesh or not mesh.get_editor_property('skeleton') or not mesh.get_editor_property('physics_asset'):
            ui=unreal.FbxImportUI()
            for k,v in dict(automated_import_should_detect_type=False,
              mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH,
              import_as_skeletal=True,import_mesh=True,import_animations=False,
              import_materials=False,import_textures=False,create_physics_asset=True).items():ui.set_editor_property(k,v)
            results=import_asset(ch['fbx'],dest+'/Mesh','SK_'+ch['name'],ui)
            meshes=[a for a in results if isinstance(a,unreal.SkeletalMesh)]
            assert len(meshes)==1,results
            mesh=meshes[0]
        slots=mesh.get_editor_property('materials')
        for slot in slots:
            slot_name=str(slot.get_editor_property('material_slot_name'))
            assert slot_name in mats,(slot_name,list(mats))
            slot.set_editor_property('material_interface',mats[slot_name])
        mesh.set_editor_property('materials',slots)
        assert lib.save_loaded_asset(mesh,False)
        sk=mesh.get_editor_property('skeleton')
        assert sk
        assert lib.save_loaded_asset(sk,False)
        physics=mesh.get_editor_property('physics_asset')
        assert physics
        assert lib.save_loaded_asset(physics,False)
        bounds=mesh.get_bounds()
        entry={'name':ch['name'],'mesh':mesh.get_path_name(),'skeleton':sk.get_path_name(),
          'material_slots':len(slots),'bounds_extent':[bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z]}
        assert 60<bounds.box_extent.z<180,entry
        report['characters'].append(entry)
        (ROOT/'Saved/FantasyGirlsImportReport.json').write_text(json.dumps(report,indent=2))
    report['status']='complete'
except Exception:
    report['status']='failed';report['error']=traceback.format_exc()
    unreal.log_error(report['error'])
finally:
    (ROOT/'Saved/FantasyGirlsImportReport.json').write_text(json.dumps(report,indent=2))
