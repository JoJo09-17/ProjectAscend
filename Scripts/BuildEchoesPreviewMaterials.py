"""Create explicitly approximate materials from audited Unity metadata."""
import gc
import json
import re
import traceback
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
SAVE=ROOT/'Saved/EchoesImport'
SOURCE=ROOT/'ThirdPartyAssets/EchoesDemo'
DEST='/Game/ArtAsset/EchoesDemo'
lib=unreal.EditorAssetLibrary
edit=unreal.MaterialEditingLibrary
assets=unreal.AssetToolsHelpers.get_asset_tools()
plan=json.loads((SOURCE/'PreviewPlans/material_preview_plan.json').read_text(encoding='utf-8'))
bindings=json.loads((SOURCE/'PreviewPlans/mesh_material_bindings.json').read_text(encoding='utf-8'))
assert plan['extraction_complete'], 'Wait for all source batches before binding materials'
imports={r['key']:r for r in map(json.loads,(SAVE/'imported.jsonl').read_text(encoding='utf-8').splitlines())}
material_log=SAVE/'materials.jsonl'
material_done={r['id']:r for r in map(json.loads,material_log.read_text(encoding='utf-8').splitlines())} if material_log.exists() else {}
errors=[]
options=json.loads((SAVE/'material_options.json').read_text()) if (SAVE/'material_options.json').exists() else {}

def expression(mat,cls,x,y,**props):
    node=edit.create_material_expression(mat,cls,x,y)
    for k,v in props.items(): node.set_editor_property(k,v)
    return node

def connect(a,out,b,slot):
    assert edit.connect_material_expressions(a,out,b,slot)

def vector_parameter(obj,name,values):
    # UE 5.7's setter implementation always returns false even after success.
    # Verify the stored value instead of trusting that return value.
    edit.set_material_instance_vector_parameter_value(obj,name,unreal.LinearColor(*values))
    actual=edit.get_material_instance_vector_parameter_value(obj,name)
    assert all(abs(a-b)<=1e-5*max(1,abs(b)) for a,b in zip((actual.r,actual.g,actual.b,actual.a),values)), name

def scalar_parameter(obj,name,value):
    edit.set_material_instance_scalar_parameter_value(obj,name,value)
    assert abs(edit.get_material_instance_scalar_parameter_value(obj,name)-value)<=1e-5*max(1,abs(value)), name

def master():
    path=DEST+'/Materials/M_Echoes_OpaquePreview'
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else None
    if mat:
        assert lib.get_metadata_tag(mat,'EchoesPreviewMaster')=='1'
        return mat
    mat=assets.create_asset('M_Echoes_OpaquePreview',DEST+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    assert mat
    color=expression(mat,unreal.MaterialExpressionVectorParameter,-650,0,parameter_name='BaseColor',default_value=unreal.LinearColor(.5,.5,.5,1))
    tex=expression(mat,unreal.MaterialExpressionTextureSampleParameter2D,-650,200,parameter_name='BaseTexture',texture=lib.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
    multiply=expression(mat,unreal.MaterialExpressionMultiply,-280,0)
    connect(color,'RGB',multiply,'A');connect(tex,'RGB',multiply,'B')
    assert edit.connect_material_property(multiply,'',unreal.MaterialProperty.MP_BASE_COLOR)
    uv=expression(mat,unreal.MaterialExpressionTextureCoordinate,-1450,350)
    transform=expression(mat,unreal.MaterialExpressionVectorParameter,-1450,550,parameter_name='UVScaleOffset',default_value=unreal.LinearColor(1,1,0,0))
    scale=expression(mat,unreal.MaterialExpressionComponentMask,-1200,500,r=True,g=True,b=False,a=False)
    offset=expression(mat,unreal.MaterialExpressionComponentMask,-1200,700,r=False,g=False,b=True,a=True)
    connect(transform,'RGBA',scale,'');connect(transform,'RGBA',offset,'')
    mul=expression(mat,unreal.MaterialExpressionMultiply,-1000,350)
    add=expression(mat,unreal.MaterialExpressionAdd,-800,350)
    connect(uv,'',mul,'A');connect(scale,'',mul,'B');connect(mul,'',add,'A');connect(offset,'',add,'B');connect(add,'',tex,'UVs')
    for name,default,prop,y in [('Roughness',.5,unreal.MaterialProperty.MP_ROUGHNESS,650),('Metallic',0,unreal.MaterialProperty.MP_METALLIC,850)]:
        node=expression(mat,unreal.MaterialExpressionScalarParameter,-300,y,parameter_name=name,default_value=default)
        assert edit.connect_material_property(node,'',prop)
    lib.set_metadata_tag(mat,'EchoesPreviewMaster','1')
    lib.set_metadata_tag(mat,'EchoesRecoveryLimit','Opaque base-color preview only. Unity shader, VFX, transparency and lighting are not reconstructed.')
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat

parent=master()
material_rows=plan['materials']
if options.get('pilot'):
    material_rows=[next(r for r in material_rows if r['mode']==mode) for mode in ('textured_preview','color_preview','neutral_preview')]
for index,row in enumerate(material_rows):
    try:
        if row['id'] in material_done: continue
        if row['mode']=='neutral_preview':
            # Uninterpreted shaders share an explicit fallback; do not inflate
            # the import with thousands of indistinguishable neutral instances.
            record={'id':row['id'],'asset':parent.get_path_name(),'mode':row['mode'],
                    'base_texture':None,'metadata_file':row['metadata_file'],'shared_unresolved_fallback':True}
            with material_log.open('a',encoding='utf-8') as f:f.write(json.dumps(record)+'\n')
            material_done[row['id']]=record
            continue
        name='MI_'+(re.sub('[^a-zA-Z0-9_]+','_',row['name']).strip('_')[:65] or 'Material')+'_'+row['id'][:12]
        path=DEST+'/Materials/Instances/'+name
        obj=lib.load_asset(path) if lib.does_asset_exist(path) else None
        if obj: assert lib.get_metadata_tag(obj,'EchoesMaterialID')==row['id']
        else: obj=assets.create_asset(name,DEST+'/Materials/Instances',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        assert obj
        edit.set_material_instance_parent(obj,parent)
        vector_parameter(obj,'BaseColor',row['base_color'])
        scalar_parameter(obj,'Roughness',row['roughness'])
        scalar_parameter(obj,'Metallic',row['metallic'])
        texrow=row.get('base_texture');resolved_texture=None
        if texrow:
            imported=imports.get('Texture2D:'+texrow['sha256'])
            assert imported, 'Base texture not imported: '+texrow['id']
            texture=lib.load_asset(imported['asset'])
            assert texture
            edit.set_material_instance_texture_parameter_value(obj,'BaseTexture',texture)
            assert edit.get_material_instance_texture_parameter_value(obj,'BaseTexture')==texture
            sx,sy=texrow['uv_scale']; ox,oy=texrow['uv_offset']
            # FbxStaticMeshImport.cpp flips V to 1-v; PNG is exported top-down.
            vector_parameter(obj,'UVScaleOffset',(sx,sy,ox,1-sy-oy))
            resolved_texture=imported['asset']
        lib.set_metadata_tag(obj,'EchoesMaterialID',row['id'])
        lib.set_metadata_tag(obj,'EchoesSourceFile',row['metadata_file'])
        lib.set_metadata_tag(obj,'EchoesPreviewMode',row['mode'])
        lib.set_metadata_tag(obj,'EchoesRecoveryLimit','Approximate opaque preview. See preserved Unity JSON for shader parameters not reconstructed.')
        edit.update_material_instance(obj)
        assert lib.save_loaded_asset(obj,False)
        record={'id':row['id'],'asset':obj.get_path_name(),'mode':row['mode'],'base_texture':resolved_texture}
        with material_log.open('a',encoding='utf-8') as f:f.write(json.dumps(record)+'\n')
        material_done[row['id']]=record
    except Exception as exc:
        errors.append({'material_id':row['id'],'error':traceback.format_exc()})
        unreal.log_warning('ECHOES_MATERIAL_FAILED '+traceback.format_exc())
        if len(errors)>=5:break
    if index%100==0:
        gc.collect();unreal.SystemLibrary.collect_garbage()
        unreal.log('ECHOES_MATERIAL_PROGRESS '+str(len(material_done)))

assigned=[];skipped=[]
for index,row in enumerate([] if options.get('pilot') or errors else bindings['bindings']):
    try:
        record=imports.get('Mesh:'+row['mesh_sha256'])
        if not record:
            skipped.append({'mesh':row['mesh_id'],'reason':'Mesh did not import'});continue
        mesh=lib.load_asset(record['asset'])
        slots=list(mesh.get_editor_property('static_materials'))
        if len(slots)!=len(row['material_ids']):
            skipped.append({'mesh':row['mesh_id'],'reason':'Imported slot count differs from source submeshes; preserved for manual binding'})
            continue
        for i,slot in enumerate(slots):
            # OBJ groups retain Slot_N. Use that evidence if importer reordered them.
            slot_name=str(slot.get_editor_property('imported_material_slot_name'))
            match=re.search(r'Slot_(\d+)',slot_name)
            source_index=int(match.group(1)) if match else i
            assert source_index<len(row['material_ids'])
            mat_id=row['material_ids'][source_index]
            mat=lib.load_asset(material_done[mat_id]['asset'])
            assert mat
            slot.set_editor_property('material_interface',mat)
        mesh.set_editor_property('static_materials',slots)
        lib.set_metadata_tag(mesh,'EchoesMaterialBinding','Unambiguous source renderer slots; approximate opaque preview materials')
        assert lib.save_loaded_asset(mesh,False)
        assigned.append(record['asset'])
    except Exception as exc:
        errors.append({'mesh_id':row['mesh_id'],'error':str(exc)})
    if index%50==0:gc.collect();unreal.SystemLibrary.collect_garbage()

summary={'source_material_mappings':len(material_done),'material_instances':len({r['asset'] for r in material_done.values() if not r.get('shared_unresolved_fallback')}),
         'shared_unresolved_mappings':sum(bool(r.get('shared_unresolved_fallback')) for r in material_done.values()),
         'master_materials':1,'assigned_meshes':len(assigned),'conflicts_preserved':len(bindings['conflicts']),
         'unbound':len(bindings['unbound']),'errors':errors,'skipped':skipped,'assigned_assets':assigned,
         'limitation':'Opaque preview materials only. Unity ShaderGraph, transparency, VFX and scene appearance are not reconstructed.'}
(SAVE/'material_summary.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
unreal.log('ECHOES_MATERIALS_COMPLETE '+str(len(material_done))+' ERRORS '+str(len(errors)))
assert not errors, 'Material pass failed; inspect material_summary.json'
