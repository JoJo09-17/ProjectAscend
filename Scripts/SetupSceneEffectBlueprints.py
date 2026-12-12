"""Create designer-owned scene effect BPs once, then preserve all authored tuning."""
import unreal
L=unreal.EditorAssetLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
profile=unreal.load_asset('/Game/Environment/DA_Environment')
assert profile
parent=unreal.load_class(None,'/Script/ProjectAscend.AscendSceneFluidActor')
assert parent
for name,smoke in [('BP_SceneFire',False),('BP_SceneSmoke',True)]:
    path='/Game/Environment/'+name
    bp=unreal.load_asset(path)
    if not bp:
        factory=unreal.BlueprintFactory()
        factory.set_editor_property('parent_class',parent)
        bp=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Environment',unreal.Blueprint,factory)
        assert bp
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        default=unreal.get_default_object(bp.generated_class())
        default.modify()
        default.set_editor_property('use_profile_presentation_settings',False)
        ninja=default.get_editor_property('ninja'); mesh=default.get_editor_property('trace_mesh'); particles=default.get_editor_property('particles')
        for component in (ninja,mesh,particles):component.modify()
        preset=profile.get_editor_property('smoke_preset' if smoke else 'fire_preset')
        material=profile.get_editor_property('smoke_material' if smoke else 'fire_material')
        ninja.set_editor_property('default_preset_asset',preset)
        ninja.set_editor_property('output_materials',[material])
        ninja.set_editor_property('output_material_selected',0)
        resolution=profile.get_editor_property('resolution')
        ninja.set_editor_property('resolution_x',resolution); ninja.set_editor_property('resolution_y',resolution)
        mesh.set_editor_property('relative_scale3d',unreal.Vector(*( [profile.get_editor_property('patch_size')*1.8/100]*3 )))
        mesh.set_editor_property('relative_location',unreal.Vector(0,0,0 if smoke else profile.get_editor_property('fire_canvas_height_offset')))
        mesh.set_material(0,material)
        particles.set_asset(profile.get_editor_property('particle_system'))
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        default=unreal.get_default_object(bp.generated_class())
        assert not default.get_editor_property('use_profile_presentation_settings')
        assert default.get_editor_property('ninja').get_editor_property('default_preset_asset')==preset
        assert default.get_editor_property('ninja').get_editor_property('output_materials')[0]==material
        assert L.save_loaded_asset(bp,False)
        print('SCENE_BLUEPRINT_CREATED',path)
    assert bp.generated_class()
    profile.set_editor_property('smoke_actor_class' if smoke else 'fire_actor_class',bp.generated_class())
    print('SCENE_BLUEPRINT_CONFIGURED',path,bp.generated_class().get_path_name())
assert L.save_loaded_asset(profile,False)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([unreal.load_asset('/Game/Environment/BP_SceneFire')])
unreal.EditorAssetLibrary.sync_browser_to_objects(['/Game/Environment/BP_SceneFire','/Game/Environment/BP_SceneSmoke'])
