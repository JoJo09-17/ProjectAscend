"""Rebuild one observed serialized Unity scene, with explicit preview-only rendering."""
import sys,json,math,re
from pathlib import Path
import unreal
sys.path.insert(0,str(Path(unreal.Paths.project_dir()).resolve()/'Scripts'))
from EchoesMapCommon import *
unreal.load_module('BinkAudioDecoder')
scene=json.loads((SOURCE/'Scenes/Forest_Prologue_02.scene.json').read_text())
audit=json.loads((SOURCE/'Scenes/scene_material_audit.json').read_text())['materials']
imports={r['key']:r for r in json.loads((ROOT/'Saved/EchoesImport/active_imported.json').read_text())}

def import_support(row):
    name=('SM_' if row['type']=='Mesh' else 'T_')+re.sub('[^A-Za-z0-9_]+','_',row['name'])[:65]+'_'+row['sha256'][:10]
    dest=DEST+'/Support/'+name
    if lib.does_asset_exist(dest):
        obj=lib.load_asset(dest)
        assert lib.get_metadata_tag(obj,'EchoesSourceSHA256')==row['sha256']
        return obj
    task=unreal.AssetImportTask()
    for k,v in dict(filename=row['file'],destination_path=DEST+'/Support',destination_name=name,automated=True,replace_existing=False,save=False).items():task.set_editor_property(k,v)
    if row['type']=='Mesh':
        opt=unreal.FbxImportUI()
        for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,import_mesh=True,import_animations=False,import_materials=False,import_textures=False,create_physics_asset=False).items():opt.set_editor_property(k,v)
        for k,v in dict(combine_meshes=True,import_uniform_scale=100.0,convert_scene=True,convert_scene_unit=False,auto_generate_collision=False,generate_lightmap_u_vs=False,remove_degenerates=False,normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS if row.get('recompute_normals_required') else unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():opt.static_mesh_import_data.set_editor_property(k,v)
        task.set_editor_property('options',opt);task.set_editor_property('factory',unreal.FbxFactory())
    else:task.set_editor_property('factory',unreal.TextureFactory())
    assets.import_asset_tasks([task])
    paths=list(task.get_editor_property('imported_object_paths'));assert paths,row['file']
    obj=lib.load_asset(paths[0]);assert obj
    lib.set_metadata_tag(obj,'EchoesMapOwner',OWNER);lib.set_metadata_tag(obj,'EchoesSourceSHA256',row['sha256'])
    assert lib.save_loaded_asset(obj,False)
    return obj

def converted(w):
    # Imported local vertex = 100*diag(-1,-1,+1)*Unity local vertex.
    # Target world = 100*(Unity Z,Unity X,Unity Y).
    order=(2,0,1);sign=(-1,-1,1)
    a=[[w[order[i]][j]*sign[j] for j in range(3)] for i in range(3)]
    loc=[100*w[i][3] for i in order]
    scale=[math.sqrt(sum(a[i][j]**2 for i in range(3))) for j in range(3)]
    assert min(scale)>1e-8
    det=a[0][0]*(a[1][1]*a[2][2]-a[1][2]*a[2][1])-a[0][1]*(a[1][0]*a[2][2]-a[1][2]*a[2][0])+a[0][2]*(a[1][0]*a[2][1]-a[1][1]*a[2][0])
    if det<0:scale[0]*=-1
    rot=[[a[i][j]/scale[j] for j in range(3)] for i in range(3)]
    shear=max(abs(sum(rot[k][i]*rot[k][j] for k in range(3))) for i,j in ((0,1),(0,2),(1,2)))
    assert shear<1e-5,('Drawable source shear',shear)
    return loc,scale,matrix_rotation(rot),a

def place(row,mesh,folder):
    loc,scale,rot,linear=converted(row['world_matrix'])
    actor=mesh_actor(mesh,row['name']+'__'+row['id'].split(':')[-1][:8],loc,scale,rot,folder=folder)
    actor.tags=list(actor.tags)+[unreal.Name('SourceRenderer='+row['id'])]
    # Verify actual UE actor basis against the converted serialized matrix.
    tr=actor.get_actor_transform()
    err=0
    for j in range(3):
        b=[0.,0.,0.];b[j]=100
        v=tr.transform_location(unreal.Vector(*b))
        err=max(err,max(abs(vv-(loc[i]+100*linear[i][j])) for i,vv in enumerate((v.x,v.y,v.z))))
    assert err<.1,('Transform roundtrip error cm',row['name'],err)
    return actor,err

def hidden_material():
    dest=DEST+'/Support/M_UnresolvedEffect_Hidden'
    if lib.does_asset_exist(dest):return lib.load_asset(dest)
    m=assets.create_asset('M_UnresolvedEffect_Hidden',DEST+'/Support',unreal.Material,unreal.MaterialFactoryNew())
    m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_MASKED)
    zero=edit.create_material_expression(m,unreal.MaterialExpressionConstant,0,0)
    zero.set_editor_property('r',0)
    assert edit.connect_material_property(zero,'',unreal.MaterialProperty.MP_OPACITY_MASK)
    edit.recompile_material(m);assert lib.save_loaded_asset(m,False)
    return m

def scene_material(row):
    action=row['recommended_action']
    if action.startswith('unresolved_'):return invisible
    obj=lib.load_asset(row['existing_ue_asset']);assert obj
    if not action.startswith('create_masked'):return obj
    name='M_Masked_'+row['source_material_id'][:12];dest=DEST+'/Support/'+name
    if lib.does_asset_exist(dest):return lib.load_asset(dest)
    # Flatten the audited preview parameters into a map-specific masked material.
    mat=assets.create_asset(name,DEST+'/Support',unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property('opacity_mask_clip_value',row.get('cutoff') or .5)
    mat.set_editor_property('two_sided',row.get('two_sided_explicit',False))
    tex=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    tex.set_editor_property('texture',edit.get_material_instance_texture_parameter_value(obj,'BaseTexture'))
    color=edit.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-500,200)
    palette=json.loads((SOURCE/'Scenes/foliage_tint_preview.json').read_text()).get(row['source_material_id'])
    color.set_editor_property('constant',unreal.LinearColor(*palette['candidate_color']) if palette and palette['has_source_green_albedo_tint'] else edit.get_material_instance_vector_parameter_value(obj,'BaseColor'))
    mul=edit.create_material_expression(mat,unreal.MaterialExpressionMultiply,-200,0)
    assert edit.connect_material_expressions(tex,'RGB',mul,'A')
    assert edit.connect_material_expressions(color,'',mul,'B')
    assert edit.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_property(tex,'A',unreal.MaterialProperty.MP_OPACITY_MASK)
    uv=edit.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate,-1000,0)
    uvp=edit.get_material_instance_vector_parameter_value(obj,'UVScaleOffset')
    uv.set_editor_property('u_tiling',uvp.r);uv.set_editor_property('v_tiling',uvp.g)
    off=edit.create_material_expression(mat,unreal.MaterialExpressionConstant2Vector,-1000,150)
    off.set_editor_property('r',uvp.b);off.set_editor_property('g',uvp.a)
    add=edit.create_material_expression(mat,unreal.MaterialExpressionAdd,-700,0)
    assert edit.connect_material_expressions(uv,'',add,'A');assert edit.connect_material_expressions(off,'',add,'B')
    assert edit.connect_material_expressions(add,'',tex,'UVs')
    rough=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-200,200)
    rough.set_editor_property('r',edit.get_material_instance_scalar_parameter_value(obj,'Roughness'))
    assert edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    lib.set_metadata_tag(mat,'EchoesMapOwner',OWNER);lib.set_metadata_tag(mat,'SourceMaterial',row['source_material_id'])
    edit.recompile_material(mat);assert lib.save_loaded_asset(mat,False)
    return mat

support={}
for filename in ('supplemental_mesh_manifest.json','terrain_import_manifest.json','terrain_texture_manifest.json'):
    for row in json.loads((SOURCE/'Scenes'/filename).read_text())['items']:
        obj=import_support(row);support[row['id']]=obj
        imports[row['type']+':'+row['sha256']]={'asset':obj.get_path_name()}
invisible=hidden_material()
materials={key:scene_material(row) for key,row in audit.items()}
world,path=begin_map('L_Echoes_Forest_Prologue_02')
report={'source_scene':scene['scene_path'],'source_variant':scene['selected_variant'],'placed':[],'skipped':[],'hidden_material_slots':0,'unassigned_source_slots':[],'max_transform_error_cm':0,'limitations':scene['limitations']}
for row in scene['renderers']:
    if not(row['active_in_hierarchy'] and row['enabled']):continue
    if not row.get('mesh_sha256'):
        report['skipped'].append({'id':row['id'],'reason':'Source has null Mesh reference'});continue
    asset=imports.get('Mesh:'+row['mesh_sha256']);assert asset, row
    mesh=lib.load_asset(asset['asset']);assert mesh
    a,err=place(row,mesh,'Source/'+row['id'].split(':')[0])
    slots=mesh.get_editor_property('static_materials')
    for i,slot in enumerate(slots):
        match=re.search(r'Slot_(\d+)',str(slot.get_editor_property('imported_material_slot_name')))
        si=int(match.group(1)) if match else i
        if si>=len(row['materials']):
            a.static_mesh_component.set_material(i,invisible)
            report['unassigned_source_slots'].append({'id':row['id'],'slot':si,'policy':'Hidden: source renderer has no material for this submesh; runtime behavior not assumed'})
            continue
        mid=row['materials'][si]['id'];assert mid in materials,mid
        mat=materials[mid];a.static_mesh_component.set_material(i,mat)
        if mat==invisible:report['hidden_material_slots']+=1
    a.static_mesh_component.set_editor_property('cast_shadow',bool(row['cast_shadows']))
    report['placed'].append({'id':row['id'],'actor':a.get_name(),'asset':mesh.get_path_name()})
    report['max_transform_error_cm']=max(report['max_transform_error_cm'],err)
    if len(report['placed'])%250==0:unreal.log('ECHOES_FOREST_PLACED '+str(len(report['placed'])))
for row in scene['terrains']:
    mesh=support[row['mesh_id']]
    mat=image_material('M_Forest_Terrain_Diffuse',support[row['mesh_id']+'_diffuse_preview'],False)
    a,err=place(row,mesh,'Source/Terrain');a.static_mesh_component.set_material(0,mat)
    report['terrain']={'actor':a.get_name(),'mesh':mesh.get_path_name(),'vertices':mesh.get_num_vertices(0),'triangles':mesh.get_num_triangles(0),'transform_error_cm':err}
setup_view(world,(6000,6200,0),(-3400,-2800,12000),(3663.6535,2439.8135,250),sun_yaw=35)
for name,eye,target in [('Spawn',(2400,1500,1300),(5000,4000,0)),('Clearing',(6500,2200,2800),(6000,6200,0))]:
    spawn(unreal.CameraActor,'Camera_'+name,eye,unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*target)),'Setup/Cameras')
save_map(world,path,report)
