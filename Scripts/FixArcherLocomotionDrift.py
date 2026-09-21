"""Remove pelvis-authored ground travel from generated Archer sequences only."""
import unreal,json
from pathlib import Path
setup=json.loads(Path(unreal.Paths.project_saved_dir(),'ArcherStatesSetup.json').read_text())
count=0
for row in setup['sequences']:
    if '/03_Walk/' not in row['source'] and '/04_Run/' not in row['source']:continue
    sequence=unreal.load_asset(row['target']);assert sequence
    assert unreal.AscendMeleeEditorLibrary.make_locomotion_in_place(sequence)
    sequence.set_editor_property('enable_root_motion',False)
    sequence.set_editor_property('force_root_lock',True)
    sequence.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence,only_if_is_dirty=False)
    count+=1
unreal.log(f'ARCHER_LOCOMOTION_DRIFT_FIXED count={count}')
