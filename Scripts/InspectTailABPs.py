import unreal,json
ar=unreal.AssetRegistryHelpers.get_asset_registry()
out=[]
for a in ar.get_assets_by_path('/Game/ArtAsset/Character/MuscularHornedGirl',recursive=True):
 if 'ABP' in str(a.asset_name): out.append({'name':str(a.asset_name),'path':str(a.package_name)})
open('D:/JoJoEngine/ProjectAscend/Saved/TailABPs.json','w').write(json.dumps(out,indent=2))
