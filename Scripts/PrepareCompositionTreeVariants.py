"""Build complete Z-up fir B/C derivatives without touching source meshes or kit manifests."""
import ast, json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=root/'Content/Developers/SkyCity/Tools/PrepareSkyGardenMeshes.py'
tree=ast.parse(source.read_text())
merge_node=next(n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name=='merge')
out=root/'Content/ArtAsset/Scene/SkyIsland/Source/CompositionTrees'
out.mkdir(parents=True,exist_ok=True)
scope={'Path':Path,'OUT':out}
exec(compile(ast.Module(body=[merge_node],type_ignores=[]),str(source),'exec'),scope)
scene=json.loads((root/'ThirdPartyAssets/EchoesDemo/Scenes/Forest_Prologue_02.scene.json').read_text())
rows=scene['renderers']
base=[next(r for r in rows if r.get('mesh_name')==n) for n in ('SM_FO_Tree_Fir_A','SM_FO_Tree_Fir_A_Foliage')]
plans=[]
for variant in ('B','C'):
    parts=[]
    for i,suffix in enumerate(('', '_Foliage')):
        name='SM_FO_Tree_Fir_'+variant+suffix
        matches=list((root/'ThirdPartyAssets/EchoesDemo/exports/Mesh').glob(name+'_*.obj'))
        matches=[p for p in matches if 'Foliage' in p.name] if suffix else [p for p in matches if 'Foliage' not in p.name]
        assert len(matches)==1,name
        parts.append(dict(mesh_file=str(matches[0]),materials=base[i]['materials']))
    plans.append(scope['merge']('SM_Composition_Fir'+variant,'Foliage',parts))
(out/'manifest.json').write_text(json.dumps(plans,indent=2))
print([(p['name'],p['height_cm']) for p in plans])
