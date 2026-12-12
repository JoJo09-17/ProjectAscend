import unreal
profile=unreal.load_asset('/Game/Combat/ElementalDragon/DA_ElementalDragon')
assert profile.get_editor_property('hit_reaction_material')==unreal.load_asset('/Game/Materials/DA_HitReact_Enemy')
assert profile.get_editor_property('enable_flight')
assert len(profile.get_editor_property('attacks'))==7
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,only_if_is_dirty=False)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([profile])
unreal.log('DRAGON_CONFIG_REVIEW_READY')
