import json
from pathlib import Path
import unreal
registry=unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
rows=[]
for asset in registry.get_assets_by_path('/Game/FluidNinjaLive', recursive=True):
    if str(asset.asset_class_path.asset_name)!='DataTable': continue
    table=asset.get_asset()
    rows.append({'path':table.get_path_name(), 'rows':json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))})
out=Path(unreal.Paths.project_dir()).resolve()/'Saved/FluidNinjaMigration/preset-inventory.json'
out.parent.mkdir(parents=True,exist_ok=True)
out.write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FLUIDNINJA_DT_INVENTORY '+str(len(rows)))
