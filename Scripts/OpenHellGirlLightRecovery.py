import unreal
p=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
stages=[p.light_attacks[2],*p.light_third_follow_ups,p.light_attacks[3]]
for a,t,b in zip(stages,(.125,.125,.125,.62),(.10,.10,.10,.14)):
 assert abs(a.movement_recovery_time-t)<.0001
 assert abs(a.movement_recovery_blend_time-b)<.0001
 assert abs(a.movement_recovery_input_threshold-.15)<.0001
assert all(a.movement_recovery_time<0 for a in list(p.light_attacks[:2])+list(p.heavy_attacks)+list(p.light_fourth_heavy_follow_ups))
unreal.EditorAssetLibrary.sync_browser_to_objects([p.get_path_name()])
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([p,p.light_attacks[2].montage,p.light_attacks[3].montage])
print('HELLGIRL_RECOVERY_SAVED_CONFIG_VERIFIED')
