"""Configure the shared Ninja RT consumer; all Ninja writers use stock encoded output."""
import unreal
import shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir())
backup=root/'Saved/ProjectileCanvas/BeforeSignedVelocity'
for relative in ['Content/FluidNinjaLive/Core/FluidSim/M_CompositeAndGradient.uasset',
                 'Content/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile.uasset',
                 'Content/Blueprints/BP_AscendPlayerCharacter.uasset']:
    target=backup/relative
    if not target.exists():
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/relative,target)
mat=unreal.load_asset('/Game/FluidNinjaLive/Core/FluidSim/M_CompositeAndGradient')
edit=unreal.MaterialEditingLibrary
if 'SignedVelocityRTInput' not in [str(n) for n in edit.get_scalar_parameter_names(mat)]:
    subtract=unreal.find_object(None,mat.get_path_name()+':MaterialExpressionSubtract_15')
    assert subtract and isinstance(subtract,unreal.MaterialExpressionSubtract)
    mode=edit.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-3850,2500)
    mode.set_editor_property('parameter_name','SignedVelocityRTInput')
    mode.set_editor_property('default_value',0.0)
    mode.set_editor_property('desc','Opt-in signed RG input: decode 2*RG instead of legacy 2*RG-1.')
    bias=edit.create_material_expression(mat,unreal.MaterialExpressionOneMinus,-3650,2500)
    assert edit.connect_material_expressions(mode,'',bias,'')
    assert edit.connect_material_expressions(bias,'',subtract,'B')
    edit.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
old='/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/RenderTargetsNinjaInput/RT_Bonfire'
path=old
rt=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else unreal.EditorAssetLibrary.duplicate_asset(old,path)
assert rt
assert rt.get_editor_property('render_target_format') in [unreal.TextureRenderTargetFormat.RTF_RGBA16F,unreal.TextureRenderTargetFormat.RTF_RGBA32F]
rt.set_editor_property('clear_color',unreal.LinearColor(0,0,0,0))
unreal.EditorAssetLibrary.save_loaded_asset(rt)
sys=unreal.load_asset('/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile')
assert unreal.AscendEnergyEditorLibrary.configure_projectile_canvas_capture(sys)
for p in ['/Game/FluidNinjaLive/FluidProjectile/WriteParticlesToPlayerCanvas']:
    assert unreal.EditorAssetLibrary.save_asset(p)
assert unreal.EditorAssetLibrary.save_loaded_asset(sys)
bp=unreal.load_asset('/Game/Blueprints/BP_AscendPlayerCharacter')
sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
found=False
for h in sub.k2_gather_subobject_data_for_blueprint(bp):
    o=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sub.k2_find_subobject_data_from_handle(h))
    if isinstance(o,unreal.FluidNinjaCppComponent):
        o.set_editor_property('SignedVelocityRenderTargetInput',True)
        o.set_editor_property('InputRenderTarget',rt)
        found=True
assert found
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
print('SIGNED_NINJA_INPUT_CONFIGURED')
