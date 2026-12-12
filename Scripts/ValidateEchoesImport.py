"""Audit final imported packages, remove superseded owned float previews, sample-load assets."""
import collections
import gc
import json
from pathlib import Path
import unreal
unreal.load_module('BinkAudioDecoder')

ROOT=Path(unreal.Paths.project_dir()).resolve()
SOURCE=ROOT/'ThirdPartyAssets/EchoesDemo'
SAVE=ROOT/'Saved/EchoesImport'
DEST='/Game/ArtAsset/EchoesDemo'
lib=unreal.EditorAssetLibrary
expected={}
rows=[]
for p in sorted((SOURCE/'batches').glob('*.json')):
    rows.extend(json.loads(p.read_text(encoding='utf-8'))['items'])
audio=json.loads((SOURCE/'Audio/manifest.json').read_text(encoding='utf-8'))
rows.extend(audio if isinstance(audio,list) else audio.get('entries',audio.get('items',[])))
for row in rows:
    if row.get('type') in ('Mesh','Texture2D','Sprite','Audio') and row.get('file') and row.get('sha256'):
        expected.setdefault(row['type']+':'+row['sha256'],row)
history=[json.loads(s) for s in (SAVE/'imported.jsonl').read_text(encoding='utf-8').splitlines()]
imported={r['key']:r for r in history}
removed=[];errors=[];missing=[]
for key,record in imported.items():
    if key in expected:continue
    # Only this task's superseded exports, with exact ownership hash, are removable.
    assert record['asset'].startswith(DEST+'/')
    if lib.does_asset_exist(record['asset']):
        obj=lib.load_asset(record['asset'])
        assert lib.get_metadata_tag(obj,'EchoesSourceSHA256')==record['source_sha256']
        assert lib.delete_asset(record['asset'])
        removed.append(record['asset'])
active={k:v for k,v in imported.items() if k in expected}
for key,row in expected.items():
    if key not in active:
        missing.append({'key':key,'name':row.get('name'),'file':row['file']});continue
    path=active[key]['asset'].split('.')[0]
    disk=ROOT/'Content'/Path(path.removeprefix('/Game/')).with_suffix('.uasset')
    if not disk.is_file():errors.append({'asset':path,'error':'Missing package file'})
registry=unreal.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous([DEST],True)
found=registry.get_assets_by_path(DEST,recursive=True)
classes=collections.Counter(str(a.asset_class_path.asset_name) for a in found)
sample=[]
for kind in ('Mesh','Texture2D','Sprite','Audio'):
    candidates=sorted((x for x in active.values() if x['type']==kind),key=lambda x:x['key'])
    step=max(1,len(candidates)//20)
    selected=candidates[::step][:20]
    if kind=='Mesh':selected += [r for r in candidates if 'MAZ_Eyes' in r.get('name','') or 'House_11c_LOD' in r.get('name','')]
    for r in selected:
        try:
            obj=lib.load_asset(r['asset']);assert obj
            entry={'asset':r['asset'],'class':obj.get_class().get_name()}
            if kind=='Mesh':
                entry['vertices']=obj.get_num_vertices(0);entry['triangles']=obj.get_num_triangles(0)
                assert entry['triangles']>0 and entry['vertices']>0
            elif kind in ('Texture2D','Sprite'):
                entry['width']=obj.blueprint_get_size_x();entry['height']=obj.blueprint_get_size_y()
                assert entry['width']>0 and entry['height']>0
            else:
                entry['duration']=obj.get_editor_property('duration')
                assert entry['duration']>0
            sample.append(entry)
        except Exception as exc:errors.append({'asset':r['asset'],'error':str(exc)})
    gc.collect();unreal.SystemLibrary.collect_garbage()
summary={'destination':DEST,'expected_unique_payloads':len(expected),'imported_unique_payloads':len(active),
         'payload_counts':dict(collections.Counter(x['type'] for x in active.values())),
         'asset_registry_count':len(found),'asset_classes':dict(classes),'missing':missing,'errors':errors,
         'superseded_owned_packages_removed':removed,'loaded_samples':sample,
         'limitations':['Mesh assets are static geometry; skeletons, skinning, blendshapes and animation are not rebuilt.',
                        'Opaque material previews are approximate; Unity shader and VFX behavior are not recreated.',
                        'No scene, prefab, terrain or gameplay reconstruction; no collision generated.',
                        'Source EXRs retain original float data; UE HDR runtime texture representation may have lower precision.']}
(SAVE/'active_imported.json').write_text(json.dumps(list(active.values()),ensure_ascii=False,indent=2),encoding='utf-8')
(SAVE/'validation.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('ECHOES_VALIDATION '+json.dumps({k:summary[k] for k in ('imported_unique_payloads','payload_counts','asset_classes')}))
assert not missing and not errors, 'Validation found missing/invalid assets; inspect validation.json'
