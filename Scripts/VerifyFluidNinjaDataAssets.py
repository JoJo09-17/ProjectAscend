"""Fresh-process read-only validation of the DT -> DA conversion."""
import json
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
manifest=json.loads((root/'Saved/FluidNinjaMigration/data-assets.json').read_text(encoding='utf-8'))
assert manifest['status']=='passed'
props=["VeloOffsetX","VeloOffsetY","VeloFromBrushMotion","VeloStrength","VeloRotate","VeloAmpNoise","InputFeedback","FlowFeedback","Divergence","BrushSize","BrushStrength","BrushHardness","DensityTxtMult","BrushPuncture","VeloDirNoise","Speed","VeloFromSimAreaMotion","SimEdgeBouncyness","FadeDensityAtSimEdge","VeloDirNoiseSize","VeloDirNoiseSpeed","EdgeMaskWidth","DensityTxtScale","DensityTxtOffsetX","DensityTxtOffsetY","BrushNoise","VeloInputTile","VeloInputOffsetSpeed","DensityInputNoiseAmp","DensityInputNoiseOffset","DensityInputNoiseTile","BrushRnd","OffsetFromSimAreaMotion"]+['EraserMode','MetaData','DensityInput','VelocityInput','DensityTemplate','VelocityTemplate','PresetMap']
for record in manifest['presets']:
    table=unreal.load_asset(record['dt'])
    asset=unreal.load_asset(record['da'])
    assert isinstance(asset,unreal.FluidNinjaPresetAsset)
    original={r['Name']:r['SourceString'] for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
    assert original==dict(asset.get_editor_property('OriginalRows'))==dict(asset.get_preset_values())
    for use_rt in (False,True):
        old=unreal.new_object(unreal.FluidNinjaCppComponent)
        new=unreal.new_object(unreal.FluidNinjaCppComponent)
        for component in (old,new):
            component.set_editor_property('UseRenderTargetAsInput',use_rt)
        old.load_preset(table)
        new.load_preset_asset(asset)
        for prop in props:
            assert old.get_editor_property(prop)==new.get_editor_property(prop), (record['dt'],prop,use_rt)
for record in manifest['blueprints']:
    path=record['bp']
    cls=unreal.load_class(None,path+'.'+path.rsplit('/',1)[-1]+'_C')
    component=unreal.get_default_object(cls).get_editor_property('NinjaLiveComponent')
    assert component.get_editor_property('DefaultPreset') is None, path+' still references DT'
    assert component.get_editor_property('DefaultPresetAsset').get_path_name()==record['da'], path+' DA not persisted'
for record in manifest['maps']:
    assert unreal.EditorLoadingAndSavingUtils.load_map(record['map'])
    actors={a.get_name():a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()}
    for expected in record['actors']:
        component=actors[expected['actor']].get_editor_property('NinjaLiveComponent')
        assert component.get_editor_property('DefaultPreset') is None
        assert component.get_editor_property('DefaultPresetAsset').get_path_name()==expected['da']

# Test a brand new DA, live field edits, texture edits and component texture overrides.
asset=unreal.new_object(unreal.FluidNinjaPresetAsset)
asset.set_editor_property('Speed',2.75)
asset.set_editor_property('BrushSize',0.42)
asset.set_editor_property('EraserMode',True)
texture=unreal.load_asset('/Game/FluidNinjaLive/Core/Assets/T_VelocityNull')
asset.set_editor_property('DensityTexture',texture)
component=unreal.new_object(unreal.FluidNinjaCppComponent)
component.load_preset_asset(asset)
assert component.get_editor_property('Speed')==2.75
assert component.get_editor_property('BrushSize')==0.42
assert component.get_editor_property('EraserMode')
assert component.get_editor_property('DensityInput')==texture
black=unreal.load_asset('/Game/FluidNinjaLive/Core/Assets/T_Black')
component.set_editor_property('OverwritePresetDensityInput',black)
component.load_preset_asset(asset)
assert component.get_editor_property('DensityInput')==black
component.set_editor_property('OverwritePresetDensityInput',None)
asset.set_editor_property('DensityTexture',None)
component.load_preset_asset(asset)
assert component.get_editor_property('DensityInput')==black
result={'status':'passed','presets':len(manifest['presets']),'load_comparisons':len(manifest['presets'])*2,
        'blueprints':len(manifest['blueprints']),'maps':len(manifest['maps']),'new_asset_edits_and_overrides':True}
(root/'Saved/FluidNinjaMigration/data-assets-verified.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
unreal.log('FLUIDNINJA_DA_FRESH_VERIFY_PASSED')

