import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
report={'selected':[a.get_path_name() for a in unreal.EditorUtilityLibrary.get_selected_assets()], 'clips':[]}
for path in unreal.EditorAssetLibrary.list_assets(root,recursive=True,include_folder=False):
    if any(k in path for k in ['/08_Combo_01/','/10_Combo_03/','/11_Combo_04/','Skill','skill']):
        seq=unreal.load_asset(path)
        if isinstance(seq,unreal.AnimSequence): report['clips'].append({'path':path,'length':seq.get_play_length()})
context=unreal.load_asset('/Game/Input/IMC_Default')
report['triggers']=[{'action':m.action.get_name(),'key':str(m.key.get_editor_property('key_name'))} for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if 'Trigger' in str(m.key.get_editor_property('key_name'))]
Path(unreal.Paths.project_saved_dir(),'FighterSkillSource.json').write_text(json.dumps(report,indent=2))
unreal.log('FIGHTER_SKILL_SOURCE_INSPECTED')
