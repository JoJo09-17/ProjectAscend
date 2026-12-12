"""Create shared 3C tuning and wire sprint-only stride rate into existing locomotion graphs."""
import unreal

path = '/Game/Combat/Player/DA_Player3C'
asset = unreal.load_asset(path)
if not asset:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.AscendPlayer3CProfile)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'DA_Player3C', '/Game/Combat/Player', unreal.AscendPlayer3CProfile, factory)
assert asset
assert unreal.EditorAssetLibrary.save_loaded_asset(asset)
for bp_path in [
    '/Game/Combat/Melee/Locomotion/ABP_Saber_Manny',
    '/Game/Combat/Ranged/Locomotion/ABP_Archer_Manny',
    '/Game/Combat/Fighter/ABP_Fighter_Manny',
]:
    bp = unreal.load_asset(bp_path)
    assert bp, bp_path
    assert unreal.AscendMeleeEditorLibrary.configure_sprint_locomotion(bp), bp_path
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp), bp_path
    unreal.log('PLAYER3C_ANIM_OK ' + bp_path)

# Inherited native component carries the shared DA reference; verify existing player BPs as well.
for bp_path in [
    '/Game/Blueprints/BP_AscendPlayerCharacter',
    '/Game/Blueprints/BP_AscendFighter',
]:
    bp = unreal.load_asset(bp_path)
    assert bp, bp_path
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    defaults = unreal.get_default_object(bp.generated_class())
    controls = defaults.get_component_by_class(unreal.AscendPlayer3CComponent)
    assert controls, bp_path
    unreal.log('PLAYER3C_COMPONENT_OK ' + bp_path + ' ' + str(controls.get_editor_property('profile')))
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
unreal.log('PLAYER3C_SETUP_COMPLETE')
