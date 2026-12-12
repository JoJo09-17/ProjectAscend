import unreal

bp=unreal.load_asset('/Game/UI/WBP_MainHUD')
assert bp
bp.modify()
cdo=unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('bShowElementAffinity',True)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
assert unreal.get_default_object(bp.generated_class()).get_editor_property('bShowElementAffinity')
print('ELEMENT_HUD_ENABLED /Game/UI/WBP_MainHUD')
