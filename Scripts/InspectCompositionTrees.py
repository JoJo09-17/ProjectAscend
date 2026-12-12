import unreal, json
from pathlib import Path
lib = unreal.EditorAssetLibrary
paths = lib.list_assets('/Game/ArtAsset/EchoesDemo/Meshes', recursive=False)
names = ('Tree_Fir_', 'CurvedTree_', 'Tree_A_', 'Tree_B_', 'YoungTree_')
selected = [p for p in paths if any(n in p for n in names) and not any(n in p for n in ('Burn', 'VFX', 'Foliage', 'Swamp'))]
selected += [p for p in lib.list_assets('/Game/ArtAsset/Scene/SkyIsland/Foliage') if any(n in p for n in ('Broadleaf', 'Fir', 'OldOak'))]
rows=[]
for p in selected:
    m=lib.load_asset(p)
    if not isinstance(m, unreal.StaticMesh): continue
    b=m.get_bounds()
    rows.append(dict(path=p, extent=b.box_extent.to_tuple(), materials=[str(s.material_interface.get_path_name()) if s.material_interface else None for s in m.static_materials]))
out=Path(unreal.Paths.project_saved_dir())/'Composition/SkyCity/tree_inventory.json'
out.write_text(json.dumps(rows, indent=2),encoding='utf-8')
print(json.dumps(rows))
