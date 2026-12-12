"""Reserve the fourth-light recovery for a reliable heavy transition."""
import unreal
for path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny','/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    profile=unreal.load_asset(path)
    assert profile and len(profile.light_fourth_heavy_follow_ups)==4
    profile.set_editor_property('prioritize_light_fourth_heavy_follow_up',True)
    profile.set_editor_property('light_fourth_heavy_input_grace',1.2)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
print('SABER_HEAVY_PRIORITY_CONFIGURED')
