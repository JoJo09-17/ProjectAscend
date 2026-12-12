"""Enable the existing editor-only simulation on the maintained scene effect BPs."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
for path in ('/Game/Environment/BP_SceneFire','/Game/Environment/BP_SceneSmoke'):
    bp=unreal.load_asset(path)
    assert bp
    # A BP-owned editor-only guide keeps this asset in the full component/viewport editor.
    subsystem=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    entries=[]
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
        data=subsystem.k2_find_subobject_data_from_handle(handle)
        obj=unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
        entries.append((handle,obj))
    guide=next((obj for _,obj in entries if isinstance(obj,unreal.ArrowComponent)),None)
    if not guide:
        root=next(h for h,o in entries if isinstance(o,unreal.SceneComponent) and o.get_name()=='SceneRoot')
        handle,failure=subsystem.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root,new_class=unreal.ArrowComponent,blueprint_context=bp))
        guide=unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(subsystem.k2_find_subobject_data_from_handle(handle))
        assert isinstance(guide,unreal.ArrowComponent),str(failure)
        subsystem.rename_subobject(handle,unreal.Text('EditorPreviewGuide'))
        guide.set_editor_property('is_editor_only',True)
    default=unreal.get_default_object(bp.generated_class())
    ninja=default.get_editor_property('ninja')
    ninja.modify()
    ninja.set_editor_property('enable_editor_preview',True)
    ninja.set_editor_property('editor_preview_brush',True)
    ninja.set_editor_property('editor_preview_fps',30)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    assert unreal.get_default_object(bp.generated_class()).get_editor_property('ninja').get_editor_property('enable_editor_preview')
    print('SCENE_EFFECT_EDITOR_PREVIEW_ENABLED',path)
bp=unreal.load_asset('/Game/Environment/BP_SceneFire')
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).close_all_editors_for_asset(bp)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([bp])
unreal.EditorAssetLibrary.sync_browser_to_objects(['/Game/Environment/BP_SceneFire'])
