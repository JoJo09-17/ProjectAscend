"""Import recovered, canonical Echoes payloads into a dedicated content root.

Run via UnrealEditor-Cmd -run=pythonscript -script=... . Settings and progress
are under Saved/EchoesImport. Never imports generated DummyDll or Unity JSON
as playable code, animation, or effects. Safe to resume completed batches.
"""
import gc
import hashlib
import json
import re
import time
from pathlib import Path
import unreal

PROJECT = Path(unreal.Paths.project_dir()).resolve()
SOURCE = PROJECT / 'ThirdPartyAssets/EchoesDemo'
SAVED = PROJECT / 'Saved/EchoesImport'
SAVED.mkdir(parents=True, exist_ok=True)
DEST = '/Game/ArtAsset/EchoesDemo'
OPTIONS = json.loads((SAVED/'options.json').read_text()) if (SAVED/'options.json').exists() else {}
MAX_ITEMS = OPTIONS.get('max_items', 600)
LOG = SAVED/'imported.jsonl'
ERROR_LOG = SAVED/'import_errors.jsonl'
assets = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
done = {}
if LOG.exists():
    for line in LOG.read_text(encoding='utf-8').splitlines():
        if line.strip():
            row = json.loads(line)
            done[row['key']] = row

def rows_from(path):
    data = json.loads(path.read_text(encoding='utf-8'))
    if isinstance(data, list):
        return data
    return data.get('exports', data.get('rows', data.get('entries', data.get('items', []))))

def entries():
    result = []
    for p in sorted((SOURCE/'batches').glob('*.json')):
        if OPTIONS.get('batches') and p.stem not in OPTIONS['batches']:
            continue
        result.extend(rows_from(p))
    audio = SOURCE/'Audio/manifest.json'
    if audio.exists() and not OPTIONS.get('batches'):
        result.extend(rows_from(audio))
    return result

def identity(row):
    return row['type'] + ':' + row['sha256']

def asset_location(row):
    kind = row['type']
    group, prefix = {'Mesh':('Meshes','SM'), 'Texture2D':('Textures','T'), 'Sprite':('UI','T_UI'), 'Audio':('Audio','A')}[kind]
    safe = re.sub(r'[^a-zA-Z0-9_]', '_', row.get('name') or Path(row['file']).stem)
    safe = re.sub('_+', '_', safe).strip('_')[:55] or kind
    name = f'{prefix}_{safe}_{row["sha256"][:12]}'
    return DEST+'/'+group, name

def import_one(row):
    file = Path(row['file'])
    if not file.is_absolute():
        file = SOURCE/file
    assert file.is_file(), str(file)
    folder, name = asset_location(row)
    dest = folder+'/'+name
    # Do not overwrite existing packages; resumes only accept our own metadata.
    if lib.does_asset_exist(dest):
        obj = lib.load_asset(dest)
        assert lib.get_metadata_tag(obj, 'EchoesSourceSHA256') == row['sha256'], 'Unowned destination: '+dest
        return obj
    task = unreal.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path=folder,destination_name=name,
                    automated=True,replace_existing=False,save=False).items():
        task.set_editor_property(k,v)
    if row['type'] == 'Mesh':
        opt = unreal.FbxImportUI()
        for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,
                        import_as_skeletal=False,import_mesh=True,import_animations=False,import_materials=False,import_textures=False,
                        create_physics_asset=False).items():
            opt.set_editor_property(k,v)
        imp = opt.static_mesh_import_data
        for k,v in dict(combine_meshes=True,import_uniform_scale=100.0,convert_scene=True,convert_scene_unit=False,
                        auto_generate_collision=False,generate_lightmap_u_vs=False,remove_degenerates=False,
                        normal_import_method=(unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS if row.get('recompute_normals_required') else unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)).items():
            imp.set_editor_property(k,v)
        task.set_editor_property('options',opt)
        task.set_editor_property('factory',unreal.FbxFactory())
    elif row['type'] in ('Texture2D','Sprite'):
        task.set_editor_property('factory',unreal.TextureFactory())
    elif row['type'] == 'Audio':
        task.set_editor_property('factory',unreal.SoundFactory())
    assets.import_asset_tasks([task])
    paths = list(task.get_editor_property('imported_object_paths'))
    assert paths, 'Importer returned no assets'
    expected = {'Mesh':unreal.StaticMesh,'Texture2D':unreal.Texture2D,'Sprite':unreal.Texture2D,'Audio':unreal.SoundWave}[row['type']]
    loaded = [lib.load_asset(p) for p in paths]
    obj = next((x for x in loaded if isinstance(x,expected)), None)
    assert obj is not None, 'Wrong asset class: '+str(paths)
    if row['type']=='Sprite':
        obj.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI)
        obj.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        obj.set_editor_property('srgb',True)
    elif row['type']=='Texture2D' and file.suffix.lower()=='.exr':
        # Unity float maps carry position/particle data, not display colours.
        obj.set_editor_property('srgb',False)
        obj.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_HDR)
        obj.set_editor_property('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    lib.set_metadata_tag(obj,'EchoesSourceSHA256',row['sha256'])
    lib.set_metadata_tag(obj,'EchoesSourceFile',str(file))
    lib.set_metadata_tag(obj,'EchoesOriginalName',str(row.get('name','')))
    lib.set_metadata_tag(obj,'EchoesRecoveryType',row['type'])
    if row['type']=='Mesh':
        lib.set_metadata_tag(obj,'EchoesRecoveryLimit','Static geometry only; no rig/animation. OBJ metres imported at scale 100. No collision generated.')
    assert lib.save_loaded_asset(obj,False), 'Save failed'
    return obj

try:
    # -nosound commandlets skip audio-device startup and its decoder modules.
    unreal.load_module('BinkAudioDecoder')
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.OBJ 0')
    pending = {}
    for row in entries():
        if row.get('type') not in ('Mesh','Texture2D','Sprite','Audio') or not row.get('file') or not row.get('sha256'):
            continue
        key=identity(row)
        if key not in done:
            pending.setdefault(key,row)
    failures=[]; imported=[]
    for key,row in list(pending.items())[:MAX_ITEMS]:
        if (SAVED/'stop_after_current.txt').exists():
            break
        try:
            obj=import_one(row)
            record={'key':key,'type':row['type'],'id':row.get('id'),'source_file':row['file'],
                    'source_sha256':row['sha256'],'name':row.get('name'),'asset':obj.get_path_name(),
                    'class':obj.get_class().get_name(),'time':time.time()}
            if isinstance(obj,unreal.StaticMesh):
                box=obj.get_bounding_box()
                record['bounds_cm']={'min':[box.min.x,box.min.y,box.min.z],'max':[box.max.x,box.max.y,box.max.z]}
                record['material_slots']=len(obj.get_editor_property('static_materials'))
            with LOG.open('a',encoding='utf-8') as f:f.write(json.dumps(record,ensure_ascii=False)+'\n')
            done[key]=record;imported.append(record)
            unreal.log('ECHOES_IMPORTED '+record['asset'])
        except Exception as exc:
            record={'key':key,'row':row,'error':str(exc)}
            with ERROR_LOG.open('a',encoding='utf-8') as f:f.write(json.dumps(record,ensure_ascii=False)+'\n')
            failures.append(record)
            unreal.log_warning('ECHOES_FAILED '+str(exc))
        if (len(imported)+len(failures))%25==0:
            gc.collect();unreal.SystemLibrary.collect_garbage()
    summary={'known_pending_before':len(pending),'attempted':len(imported)+len(failures),'imported':len(imported),
             'failures':len(failures),'total_imported':len(done),'remaining_known':len(pending)-len(imported),
             'destination':DEST,'limitations':['All meshes are static snapshots, not skeletal meshes.',
               'No scene/prefab/gameplay reconstruction. Materials handled in separate pass.','No collision generated.']}
    (SAVED/'latest_batch.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
    unreal.log('ECHOES_BATCH_COMPLETE '+json.dumps(summary))
except Exception:
    import traceback
    (SAVED/'fatal.txt').write_text(traceback.format_exc(),encoding='utf-8')
    raise
