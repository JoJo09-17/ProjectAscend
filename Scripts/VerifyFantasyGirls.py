"""Reload and audit all six imported character asset sets in the user's editor."""
import json
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir())
manifest=json.loads((root/'ThirdPartyAssets/AnimeGoat/manifest.json').read_text())
paths=['/Game/ArtAsset/Character/'+c['name'] for c in manifest]
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(paths,True)
report=[]
for ch,folder in zip(manifest,paths):
    mesh=unreal.load_asset(folder+'/Mesh/SK_'+ch['name'])
    assert isinstance(mesh,unreal.SkeletalMesh)
    skeleton=mesh.get_editor_property('skeleton')
    physics=mesh.get_editor_property('physics_asset')
    assert skeleton and physics
    assert skeleton.get_path_name().startswith(folder+'/')
    slots=mesh.get_editor_property('materials')
    for slot in slots:
        mat=slot.get_editor_property('material_interface')
        assert mat and mat.get_path_name().startswith(folder+'/Materials/')
    textures=[]
    for md in ch['materials']:
        if md['texture']:
            tex=unreal.load_asset(folder+'/Textures/'+Path(md['texture']).stem)
            assert isinstance(tex,unreal.Texture2D)
            assert tex.blueprint_get_size_x()>0 and tex.blueprint_get_size_y()>0
            textures.append(tex.get_path_name())
    report.append({'name':ch['name'],'mesh':mesh.get_path_name(),'materials':len(slots),
        'textures':len(textures),'skeleton':skeleton.get_path_name(),'physics':physics.get_path_name()})
assert len(report)==6
(root/'Saved/FantasyGirlsVerifyReport.json').write_text(json.dumps({'status':'complete','characters':report},indent=2))
unreal.EditorAssetLibrary.sync_browser_to_objects([x['mesh'] for x in report])
print('FANTASY_GIRLS_VERIFIED '+str(len(report)))
