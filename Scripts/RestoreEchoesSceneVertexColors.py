"""UE editor Python: rebuild scene-only StaticMesh copies with original vertex masks.

Enable GeometryScripting,PythonScriptPlugin,EditorScriptingUtilities at startup.
Never alters a shared imported StaticMesh or any material graph.  Corner expansion
preserves discontinuous source colors, normals, UV0 and OBJ Slot_N assignments.
Source color normalization must be explicitly recorded by the extraction step.
"""
import json, math, pathlib, re, traceback, hashlib
import unreal as u

PROJECT=pathlib.Path(u.Paths.project_dir()).resolve()
ROOT=PROJECT/'ThirdPartyAssets/EchoesDemo'
SCENES=ROOT/'Scenes'
SAVED=PROJECT/'Saved/EchoesMaps'
SAVED.mkdir(parents=True,exist_ok=True)
DEST='/Game/ArtAsset/EchoesDemo/Maps/Support/ColoredMeshes'
OPTIONS=json.loads((SAVED/'vertex_color_options.json').read_text()) if (SAVED/'vertex_color_options.json').is_file() else {}

def checked_outcome(value):
    if isinstance(value,tuple):
        for item in value:
            if isinstance(item,u.GeometryScriptOutcomePins):
                if item != u.GeometryScriptOutcomePins.SUCCESS:
                    raise RuntimeError('GeometryScript outcome: '+str(item))

def read_obj(filename):
    verts=[];uvs=[];normals=[];groups={};slot=0
    for line in pathlib.Path(filename).read_text().splitlines():
        t=line.split()
        if not t:continue
        if t[0]=='v':verts.append(tuple(map(float,t[1:4])))
        elif t[0]=='vt':uvs.append(tuple(map(float,t[1:3])))
        elif t[0]=='vn':normals.append(tuple(map(float,t[1:4])))
        elif t[0]=='usemtl':
            match=re.fullmatch(r'Slot_(\d+)',t[1])
            if not match:raise ValueError('Unexpected OBJ material '+t[1])
            slot=int(match.group(1))
        elif t[0]=='f':
            if len(t)!=4:raise ValueError('Expected triangulated original OBJ')
            corners=[]
            for token in t[1:]:
                v,vt,vn=token.split('/')
                corners.append((int(v)-1,int(vt)-1,int(vn)-1))
            groups.setdefault(slot,[]).append(corners)
    return verts,uvs,normals,groups

def normalized_colors(data):
    if 'colors_rgba_normalized' in data:
        result=data['colors_rgba_normalized']
    elif data.get('colors_normalized') is True or data.get('color_values_normalized') is True:
        result=data['colors_rgba']
    elif 'color_divisor' in data:
        divisor=float(data['color_divisor'])
        result=[[x/divisor for x in c] for c in data['colors_rgba']]
    elif data.get('color_encoding') in ('UNorm8','UNorm8_raw','raw_unorm8','uint8'):
        result=[[x/255.0 for x in c] for c in data['colors_rgba']]
    elif data.get('color_encoding') in ('Float32','Float16','normalized_float'):
        result=data['colors_rgba']
    else:
        raise ValueError('Sidecar must declare normalized colors or color_divisor from source vertex-channel format; cannot infer encoding from extrema')
    if not all(len(c)==4 and all(math.isfinite(v) and -1e-6<=v<=1.000001 for v in c) for c in result):
        raise ValueError('Invalid normalized RGBA data')
    return result

def build_one(row, imported):
    side=pathlib.Path(row['file']);data=json.loads(side.read_text());colors=normalized_colors(data)
    src=u.load_asset(imported['asset'])
    if not isinstance(src,u.StaticMesh):raise TypeError('Not a StaticMesh: '+imported['asset'])
    verts,uvs,normals,groups=read_obj(imported['source_file'])
    if len(verts)!=len(colors):raise ValueError('OBJ vertex order/count differs from sidecar')
    max_error=max(abs(a-b) for ov,sv in zip(verts,data['positions_unity']) for a,b in zip(ov,(-sv[0],sv[1],sv[2])))
    if max_error>0.00002:raise ValueError('OBJ original vertex-index correspondence failed: '+str(max_error))
    # UE legacy OBJ/FBX path stores (OBJ.x,-OBJ.y,OBJ.z)*100, UV=(u,1-v),
    # and uses original OBJ polygon corner order. Match imported geometry exactly.
    expected_min=[min(v[k]*(-100 if k==1 else 100) for v in verts) for k in range(3)]
    expected_max=[max(v[k]*(-100 if k==1 else 100) for v in verts) for k in range(3)]
    bounds=src.get_bounding_box()
    actual_min=[bounds.min.x,bounds.min.y,bounds.min.z];actual_max=[bounds.max.x,bounds.max.y,bounds.max.z]
    if max(abs(a-b) for a,b in zip(expected_min+expected_max,actual_min+actual_max))>0.2:
        raise ValueError('Source imported bounds do not match asserted OBJ coordinate transform')
    mesh=u.DynamicMesh();expected_triangles=0
    for slot,faces in sorted(groups.items()):
        pv=[];pn=[];pu=[];pc=[];pt=[]
        for face in faces:
            start=len(pv)
            for vi,ti,ni in face:
                x,y,z=verts[vi];nx,ny,nz=normals[ni];tu,tv=uvs[ti]
                pv.append(u.Vector(x*100,-y*100,z*100))
                pn.append(u.Vector(nx,-ny,nz))
                pu.append(u.Vector2D(tu,1-tv))
                pc.append(u.LinearColor(*colors[vi]))
            pt.append(u.IntVector(start,start+1,start+2))
        buffers=u.GeometryScriptSimpleMeshBuffers()
        buffers.set_editor_property('vertices',pv)
        buffers.set_editor_property('normals',pn)
        buffers.set_editor_property('uv0',pu)
        buffers.set_editor_property('vertex_colors',pc)
        buffers.set_editor_property('triangles',pt)
        u.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh,buffers,material_id=slot)
        expected_triangles+=len(faces)
    if mesh.get_triangle_count()!=expected_triangles:
        raise RuntimeError('GeometryScript dropped triangles')
    package=DEST+'/SM_VC_'+row['mesh_id']
    if u.EditorAssetLibrary.does_asset_exist(package):
        target=u.load_asset(package)
        if u.EditorAssetLibrary.get_metadata_tag(target,'EchoesVertexColorSourceID')!=row['mesh_id']:
            raise RuntimeError('Destination exists without matching provenance: '+package)
    else:
        target=u.EditorAssetLibrary.duplicate_asset(imported['asset'],package)
        if not target:raise RuntimeError('Duplicate failed')
        u.EditorAssetLibrary.set_metadata_tag(target,'EchoesVertexColorSourceID',row['mesh_id'])
    opt=u.GeometryScriptCopyMeshToAssetOptions()
    opt.set_editor_property('enable_recompute_normals',False)
    opt.set_editor_property('enable_recompute_tangents',True)
    opt.set_editor_property('enable_remove_degenerates',False)
    opt.set_editor_property('replace_materials',False)
    opt.set_editor_property('emit_transaction',False)
    opt.set_editor_property('use_build_scale',False)
    result=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh,target,opt,u.GeometryScriptMeshWriteLOD(),use_section_materials=True)
    checked_outcome(result)
    u.EditorAssetLibrary.set_metadata_tag(target,'EchoesVertexColorSidecarSHA256',hashlib.sha256(side.read_bytes()).hexdigest())
    u.EditorAssetLibrary.set_metadata_tag(target,'EchoesOriginalMeshSHA256',row['mesh_sha256'])
    u.EditorAssetLibrary.set_metadata_tag(target,'EchoesVertexColorUsage','Raw normalized source RGBA masks restored; shader channel usage unresolved; not multiplied into albedo.')
    if not u.EditorAssetLibrary.save_loaded_asset(target):raise RuntimeError('Save failed')
    # SourceModel roundtrip verifies saved color overlay, not merely the in-memory input.
    verify=u.DynamicMesh()
    readlod=u.GeometryScriptMeshReadLOD();readlod.set_editor_property('lod_type',u.GeometryScriptLODType.SOURCE_MODEL)
    checked_outcome(u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(target,verify,u.GeometryScriptCopyMeshFromAssetOptions(),readlod))
    result=u.GeometryScript_VertexColors.get_mesh_per_vertex_colors(verify,blend_split_vertex_values=False)
    cl=next((x for x in result if isinstance(x,u.GeometryScriptColorList)),None)
    if cl is None:raise RuntimeError('Roundtrip color list missing')
    back=u.GeometryScript_List.convert_color_list_to_array(cl)
    if not back:raise RuntimeError('Roundtrip color list empty')
    src_colors={tuple(round(float(c)*255) for c in col) for col in colors}
    restored_colors={tuple(round(float(c)*255) for c in (v.r,v.g,v.b,v.a)) for v in back}
    # Unreferenced original vertices need not survive; every reconstructed value must be sourced.
    unexpected=restored_colors-src_colors
    if unexpected:raise RuntimeError('Roundtrip introduced unexpected RGBA byte values: '+str(list(unexpected)[:8]))
    return {'mesh_id':row['mesh_id'],'mesh_sha256':row['mesh_sha256'],'source_asset':imported['asset'],'asset':target.get_path_name(),
        'source_vertices':len(verts),'expanded_vertices':expected_triangles*3,'triangles':expected_triangles,'source_material_slots':sorted(groups),
        'restored_unique_colors':len(restored_colors),'color_sidecar':str(side),'roundtrip_color_verified':True,
        'normals_uv0_material_slots_preserved':True,'shader_usage_restored':False}

def main():
    manifest=json.loads((SCENES/'vertex_color_manifest.json').read_text())
    imported={}
    for line in (PROJECT/'Saved/EchoesImport/imported.jsonl').read_text().splitlines():
        r=json.loads(line)
        if r.get('type')=='Mesh':imported[r['source_sha256']]=r
    rows=[r for r in manifest['meshes'] if r.get('file')]
    if OPTIONS.get('mesh_ids'):rows=[r for r in rows if r['mesh_id'] in OPTIONS['mesh_ids']]
    if OPTIONS.get('max_meshes'):rows=rows[:int(OPTIONS['max_meshes'])]
    complete=[];failed=[]
    u.EditorAssetLibrary.make_directory(DEST)
    for i,row in enumerate(rows):
        try:
            result=build_one(row,imported[row['mesh_sha256']]);complete.append(result)
            u.log('ECHOES_VERTEX_COLOR '+str(i+1)+'/'+str(len(rows))+' '+row['mesh_name'])
        except Exception as e:
            failed.append({'mesh_id':row['mesh_id'],'name':row['mesh_name'],'error':str(e),'traceback':traceback.format_exc()})
            u.log_error('ECHOES_VERTEX_COLOR_FAILED '+row['mesh_id']+' '+str(e))
        (SAVED/'vertex_color_result.json').write_text(json.dumps({'attempted':i+1,'selected':len(rows),'successful':len(complete),'failed':failed,'meshes':complete,'by_source_mesh_id':{r['mesh_id']:r['asset'] for r in complete},'by_source_mesh_sha256':{r['mesh_sha256']:r['asset'] for r in complete}},indent=2))
        if (i+1)%5==0:u.SystemLibrary.collect_garbage()
    if failed:raise RuntimeError(str(len(failed))+' vertex color mesh copies failed; see vertex_color_result.json')

if __name__=='__main__':main()
