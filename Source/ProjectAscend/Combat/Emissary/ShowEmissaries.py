import unreal,json
from pathlib import Path
report=json.loads(Path(unreal.Paths.project_saved_dir(),'EmissaryPIE.json').read_text(encoding='utf-8'))
assert report['status']=='passed',report
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
assert not any(a.get_actor_label().startswith('Emissary_QA_') for a in actors),'Temporary test actor remains'
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
unreal.EditorAssetLibrary.sync_browser_to_objects(['/Game/Blueprints/AI/Emissaries/BP_Emissary_'+n for n in ['Wind','Thunder','Water','Fire','Earth']])
print('EMISSARY_READY',report)
