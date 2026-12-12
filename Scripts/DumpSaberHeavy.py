import unreal
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
print('path={}'.format(profile.get_path_name()))
heavies = profile.get_editor_property('heavy_attacks')
lights = profile.get_editor_property('light_attacks')
print('heavy_count={} light_count={}'.format(len(heavies), len(lights)))
legacy = profile.get_editor_property('heavy_attack')
print('legacy montage={} rate={} damage={}'.format(
    legacy.get_editor_property('montage').get_name() if legacy.get_editor_property('montage') else None,
    legacy.get_editor_property('play_rate'), legacy.get_editor_property('damage')))
for index, attack in enumerate(heavies):
    print('heavy[{}] {} rate={} dmg={}'.format(index, attack.get_editor_property('montage').get_name(),
                                               attack.get_editor_property('play_rate'), attack.get_editor_property('damage')))
print('style={}'.format(profile.get_editor_property('combat_style')))
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
print('dirty_contains_saber={}'.format(any('DA_Saber_Manny' in name for name in dirty)))
