"""Convert the Fighter dodge clips to in-place and re-sync their foot IK goals."""
import unreal, json
from pathlib import Path

MANNY = '/Game/Combat/Fighter/Manny'
library = unreal.AscendMeleeEditorLibrary
DODGES = ['Fighter_Dodge_Front_Seq', 'Fighter_Dodge_Front_R_45_Seq', 'Fighter_Dodge_R_Seq',
          'Fighter_Dodge_Back_R_45_Seq', 'Fighter_Dodge_Back_Seq', 'Fighter_Dodge_Back_L_45_Seq',
          'Fighter_Dodge_L_Seq', 'Fighter_Dodge_Front_L_45_Seq', 'Fighter_Dodge_to_Run_F_Seq']
report = {'sequences': [], 'status': 'pending'}


def pelvis_travel(sequence):
    """Horizontal component-space travel of the pelvis across the clip, in cm."""
    length = sequence.get_play_length()
    start = None
    worst = 0.0
    for step in range(9):
        pose = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'pelvis', length * step / 8, False)
        x, y = pose.translation.x, pose.translation.y
        if start is None:
            start = (x, y)
        worst = max(worst, ((x - start[0]) ** 2 + (y - start[1]) ** 2) ** .5)
    return round(worst, 1)


for name in DODGES:
    sequence = unreal.load_asset(f'{MANNY}/{name}')
    assert sequence, name
    before = pelvis_travel(sequence)
    if before > 25.0:
        # Locking the root does not remove travel authored on the pelvis, so convert first and
        # only then sync the feet, otherwise the mesh walks away from the capsule. A dodge keeps
        # some pelvis sway (crouch and lean), so the target is tens of cm, not zero.
        assert library.make_locomotion_in_place(sequence), name
        assert library.sync_foot_ik_tracks(sequence), name
        sequence.set_editor_property('enable_root_motion', False)
        sequence.set_editor_property('force_root_lock', True)
        sequence.set_editor_property('root_motion_root_lock', unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
        after = pelvis_travel(sequence)
    else:
        after = before
    report['sequences'].append({'name': name, 'travel_before_cm': before, 'travel_after_cm': after,
                                'in_place': after < 25.0})
    assert after < 25.0, (name, after)

report['status'] = 'complete'
Path(unreal.Paths.project_saved_dir(), 'FighterDodgeInPlace.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_DODGE_IN_PLACE_DONE')
