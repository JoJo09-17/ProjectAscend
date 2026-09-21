import unreal,json
from pathlib import Path
setup=json.loads(Path(unreal.Paths.project_saved_dir(),'SaberLocomotionSetup.json').read_text())
for row in setup['sequences']:
    sequence=unreal.load_asset(row['target'])
    assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence,only_if_is_dirty=False)
unreal.log('SABER_FOOT_IK_FIXED')
