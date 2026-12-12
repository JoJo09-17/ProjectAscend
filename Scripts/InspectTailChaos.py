import unreal,json
ar=unreal.AssetRegistryHelpers.get_asset_registry()
out={}
for p in ['/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay','/Game/ArtAsset/Character/MuscularHornedGirl']:
 out[p]=[str(a.asset_name)+':'+str(a.get_full_name()) for a in ar.get_assets_by_path(p,recursive=True) if any(x.lower() in str(a.asset_name).lower() for x in ['anim','physics','fighter'])]
pa=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter_PhysicsAsset')
out['constraints']=str(pa.get_constraints(True))
mesh=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter')
out['mesh_pa']=str(mesh.get_editor_property('physics_asset'))
out['mesh_dir']=[x for x in dir(mesh) if 'skeleton' in x.lower()]
open('D:/JoJoEngine/ProjectAscend/Saved/TailInspect.json','w').write(json.dumps(out,indent=2))
