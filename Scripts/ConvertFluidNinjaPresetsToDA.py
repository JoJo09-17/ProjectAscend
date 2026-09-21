"""Convert FluidNinja preset DTs to typed DAs, validate equivalent loads, rebind native assets only."""
import json
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
report={'status':'running','presets':[],'blueprints':[],'maps':[]}
OUT=ROOT/'Saved/FluidNinjaMigration/data-assets.json'
NUMERIC=["VeloOffsetX","VeloOffsetY","VeloFromBrushMotion","VeloStrength","VeloRotate","VeloAmpNoise","InputFeedback","FlowFeedback","Divergence","BrushSize","BrushStrength","BrushHardness","DensityTxtMult","BrushPuncture","VeloDirNoise","Speed","VeloFromSimAreaMotion","SimEdgeBouncyness","FadeDensityAtSimEdge","VeloDirNoiseSize","VeloDirNoiseSpeed","EdgeMaskWidth","DensityTxtScale","DensityTxtOffsetX","DensityTxtOffsetY","BrushNoise","VeloInputTile","VeloInputOffsetSpeed","DensityInputNoiseAmp","DensityInputNoiseOffset","DensityInputNoiseTile","BrushRnd","OffsetFromSimAreaMotion"]

def save_report():
    OUT.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')

def equivalent(table, asset):
    assert dict(asset.get_editor_property('OriginalRows'))=={
        r['Name']:r['SourceString'] for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
    assert dict(asset.get_preset_values())==dict(asset.get_editor_property('OriginalRows')), 'Conversion changed source strings'
    for use_rt in (False,True):
        old=unreal.new_object(unreal.FluidNinjaCppComponent)
        new=unreal.new_object(unreal.FluidNinjaCppComponent)
        for component in (old,new):
            component.load_preset(unreal.load_asset('/Game/FluidNinjaLive/Presets/DT_NinjaLive_Default'))
            component.set_editor_property('UseRenderTargetAsInput',use_rt)
        old.load_preset(table)
        new.load_preset_asset(asset)
        for prop in NUMERIC+['EraserMode','MetaData','DensityInput','VelocityInput','DensityTemplate','VelocityTemplate','PresetMap']:
            assert old.get_editor_property(prop)==new.get_editor_property(prop), (table.get_path_name(),prop,use_rt)
        assert new.get_editor_property('LoadedDataTable') is None
        assert new.get_editor_property('LoadedPresetAsset')==asset

def bind(component, assets):
    table=component.get_editor_property('DefaultPreset')
    da=component.get_editor_property('DefaultPresetAsset')
    if table:
        assert table.get_path_name() in assets, 'Unconverted preset '+table.get_path_name()
        da=assets[table.get_path_name()]
    if not da:
        da=unreal.load_asset('/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default')
    assert da
    component.set_editor_property('DefaultPresetAsset',da)
    component.set_editor_property('DefaultPreset',None)
    return da.get_path_name()

try:
    registry=unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(True)
    tables=[a for a in registry.get_assets_by_path('/Game/FluidNinjaLive',recursive=True)
            if str(a.asset_class_path.asset_name)=='DataTable']
    tools=unreal.AssetToolsHelpers.get_asset_tools()
    assets={}
    for entry in tables:
        table=entry.get_asset()
        folder=str(entry.package_path)
        name='DA_'+table.get_name().removeprefix('DT_')
        path=folder+'/'+name
        da=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
        if da:
            assert isinstance(da,unreal.FluidNinjaPresetAsset), 'Destination collision '+path
            assert da.get_editor_property('SourceTablePath')==table.get_path_name(), 'Source mismatch '+path
            # Never overwrite later user edits on a rerun.
        else:
            factory=unreal.DataAssetFactory()
            factory.set_editor_property('data_asset_class',unreal.FluidNinjaPresetAsset)
            da=tools.create_asset(name,folder,unreal.FluidNinjaPresetAsset,factory)
            assert da and da.import_from_data_table(table), 'Conversion failed '+path
        equivalent(table,da)
        assert unreal.EditorAssetLibrary.save_loaded_asset(da,only_if_is_dirty=False)
        assets[table.get_path_name()]=da
        report['presets'].append({'dt':table.get_path_name(),'da':da.get_path_name(),'rows':len(da.get_editor_property('OriginalRows'))})
    assert len(assets)==len(tables)==344
    save_report()
    cpp_assets=registry.get_assets_by_path('/Game/FluidNinjaLive/Cpp',recursive=True)
    for entry in cpp_assets:
        if str(entry.asset_class_path.asset_name)!='Blueprint': continue
        path=str(entry.package_name)
        cls=unreal.load_class(None,path+'.'+str(entry.asset_name)+'_C')
        if not cls: continue
        cdo=unreal.get_default_object(cls)
        if not isinstance(cdo,unreal.FluidNinjaCppActor): continue
        component=cdo.get_editor_property('NinjaLiveComponent')
        da_path=bind(component,assets)
        assert unreal.EditorAssetLibrary.save_loaded_asset(entry.get_asset(),only_if_is_dirty=False)
        report['blueprints'].append({'bp':path,'da':da_path})
    # Original BP instances are untouched; only native instances in Cpp maps change.
    for entry in cpp_assets:
        if str(entry.asset_class_path.asset_name)!='World': continue
        path=str(entry.package_name)
        world=unreal.EditorLoadingAndSavingUtils.load_map(path)
        assert world
        changed=[]
        actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
        for actor in actors:
            if not isinstance(actor,unreal.FluidNinjaCppActor): continue
            da_path=bind(actor.get_editor_property('NinjaLiveComponent'),assets)
            changed.append({'actor':actor.get_name(),'da':da_path})
        if changed:
            assert unreal.EditorLoadingAndSavingUtils.save_map(world,path)
            report['maps'].append({'map':path,'actors':changed})
    report['status']='passed'
    save_report()
    unreal.log('FLUIDNINJA_DA_CONVERSION_PASSED '+str(len(assets)))
except Exception as error:
    report['status']='failed'
    report['error']=str(error)
    save_report()
    raise
