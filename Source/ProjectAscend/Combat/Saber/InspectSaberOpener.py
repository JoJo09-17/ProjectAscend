import unreal
skill=unreal.load_asset('/Game/Combat/Saber/Skills/Spin/DA_Saber_Spin')
for i,s in enumerate(skill.stages):
    print('SABER_STAGE',i,s.export_text())
    print('MONTAGE',s.montage.get_path_name(),s.montage.get_play_length())
    print('REFERENCES',unreal.EditorAssetLibrary.find_package_referencers_for_asset(s.montage.get_path_name(),False))
print('PIE',unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
