"""Author the unequipped element as a monochrome Niagara weapon ribbon."""
import unreal,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
from SaberElementFXConfig import FIELDS,snapshot
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assets=unreal.EditorAssetLibrary
folder='/Game/Combat/FX/Saber/Light/'
fxset=unreal.load_asset(folder+'DA_SaberFX_Light_Set')
fire=unreal.load_asset(folder+'DA_SaberFX_Fire')
water=unreal.load_asset(folder+'DA_SaberFX_Water')
before={p.get_path_name():{str(k):snapshot(v) for k,v in p.cues.items()} for p in (fire,water)}
material_source=unreal.load_asset('/Game/TrailMaster/Material/MaterialInstance/Trail/MI_Trail_013')
material_path='/Game/ArtAsset/VFX/Niagara/Katana/MI_Katana_NeutralTrail'
material=unreal.load_asset(material_path)
if not material:
    factory=unreal.MaterialInstanceConstantFactoryNew()
    material=unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_Katana_NeutralTrail','/Game/ArtAsset/VFX/Niagara/Katana',unreal.MaterialInstanceConstant,factory)
material.modify()
unreal.MaterialEditingLibrary.set_material_instance_parent(material,material_source)
for name,color in (('Color A',unreal.LinearColor(0,0,0,1)),('Color B',unreal.LinearColor(1,1,1,1))):
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(material,name,color)
unreal.MaterialEditingLibrary.update_material_instance(material)
assert assets.save_loaded_asset(material,False)
system_path='/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_NeutralTrail'
system=unreal.load_asset(system_path)
if not system:
    system=assets.duplicate_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterTrail',system_path)
assert system
renderers=[]
for renderer in unreal.ObjectIterator(unreal.NiagaraRibbonRendererProperties):
    if renderer.get_path_name().startswith(system.get_path_name()+':'):
        renderer.modify()
        renderer.set_editor_property('material',material)
        renderers.append(renderer)
assert renderers
# Remove the inherited blue tint while retaining the ribbon's alpha lifetime curve.
writes=unreal.AscendEnergyEditorLibrary.set_module_input_on_system(system,'MakeLinearColorFromVectorAndFloat','Vector (RGB)','X=1 Y=1 Z=1')
assert writes>0
curves=0
for curve in unreal.ObjectIterator(unreal.NiagaraDataInterfaceVectorCurve):
    if curve.get_path_name().startswith(system.get_path_name()+':'):
        curve.modify()
        x=curve.get_editor_property('x_curve')
        curve.set_editor_property('y_curve',x)
        curve.set_editor_property('z_curve',x)
        curves+=1
# Finalize requests a full compile after updating the renderer and curve interfaces.
context=unreal.FXConverterUtilitiesLibrary.create_system_conversion_context(system)
context.finalize()
context.cleanup()
assert assets.save_loaded_asset(system,False)
profile_path=folder+'DA_SaberFX_None'
profile=unreal.load_asset(profile_path)
if not profile:
    factory=unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class',unreal.AscendElementFXProfile)
    profile=unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_SaberFX_None',folder.rstrip('/'),unreal.AscendElementFXProfile,factory)
entries={}
trails=0
for key,source in fire.cues.items():
    reference=water.cues.get(key,source)
    cue=unreal.AscendElementFXCue()
    cue.set_editor_property('mode',unreal.AscendFXOverride.REPLACE)
    copies=[]
    for original in reference.weapon_trails:
        copy=unreal.new_object(type(original),outer=profile)
        for field in FIELDS['weapon_trails']:
            copy.set_editor_property(field,original.get_editor_property(field))
        copy.set_editor_property('niagara_system',system)
        copies.append(copy)
        trails+=1
    cue.set_editor_property('weapon_trails',copies)
    entries[key]=cue
assert trails>0
profile.set_editor_property('cues',entries)
mapping=dict(fxset.elements)
mapping[unreal.AscendElement.NONE]=profile
fxset.set_editor_property('elements',mapping)
for a in (profile,fxset): assert assets.save_loaded_asset(a,False)
for p in (fire,water):
    assert {str(k):snapshot(v) for k,v in p.cues.items()}==before[p.get_path_name()]
for cue in profile.cues.values():
    assert not cue.canvas_parameters and not cue.bursts
    assert all(t.get_editor_property('niagara_system')==system for t in cue.weapon_trails)
assert material.get_editor_property('parent')==material_source
report=dict(cues=len(entries),weapon_trails=trails,renderers=len(renderers),monochrome_curves=curves,profile=profile.get_path_name(),system=system.get_path_name(),material=material.get_path_name())
Path(unreal.Paths.project_saved_dir(),'SaberNeutralTrail.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([profile,system])
print('SABER_NEUTRAL_TRAIL_CONFIGURED',report)
