import unreal,json,math
from pathlib import Path

saved=Path(unreal.Paths.project_saved_dir())
setup=json.loads((saved/'ArcherStatesSetup.json').read_text())
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
assert profile.get_editor_property('locomotion_anim_class')==unreal.EditorAssetLibrary.load_blueprint_class(setup['blueprint'])
position_error=0.0;rotation_error=0.0
max_loop_seam=0.0;max_loop_sway=0.0
for row in setup['sequences']:
    sequence=unreal.load_asset(row['target'])
    assert sequence.get_editor_property('skeleton')==target.get_editor_property('skeleton')
    assert not sequence.get_editor_property('enable_root_motion') and sequence.get_editor_property('force_root_lock')
    is_ground='/03_Walk/' in row['source'] or '/04_Run/' in row['source']
    hips=[]
    for phase in [0,.125,.25,.375,.5,.625,.75,.875,1]:
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence,sequence.get_play_length()*phase,unreal.AnimPoseEvaluationOptions())
        if is_ground:
            hips.append(unreal.AnimPoseExtensions.get_bone_pose(pose,'pelvis',unreal.AnimPoseSpaces.WORLD).translation)
        for side in ['l','r']:
            foot=unreal.AnimPoseExtensions.get_bone_pose(pose,'foot_'+side,unreal.AnimPoseSpaces.WORLD)
            ik=unreal.AnimPoseExtensions.get_bone_pose(pose,'ik_foot_'+side,unreal.AnimPoseSpaces.WORLD)
            distance=(foot.translation-ik.translation).length()
            dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in ['x','y','z','w']))
            angle=math.degrees(2*math.acos(min(1.0,dot)))
            assert math.isfinite(distance) and distance<1.0,f'{sequence.get_name()} phase={phase} side={side} position={distance}'
            assert math.isfinite(angle) and angle<2.0,f'{sequence.get_name()} phase={phase} side={side} angle={angle}'
            position_error=max(position_error,distance);rotation_error=max(rotation_error,angle)
    if is_ground:
        drift=hips[-1]-hips[0]
        horizontal=math.hypot(drift.x,drift.y)
        assert horizontal<1.0,f'{sequence.get_name()} authored movement remains: {horizontal} cm'
        if '_Loop_' in row['source']:
            sway=max(math.hypot((p-hips[0]).x,(p-hips[0]).y) for p in hips)
            assert sway<20.0,f'{sequence.get_name()} model leaves capsule: {sway} cm'
            max_loop_seam=max(max_loop_seam,horizontal);max_loop_sway=max(max_loop_sway,sway)
        else:
            sway=max(math.hypot((p-hips[0]).x,(p-hips[0]).y) for p in hips)
            assert sway<1.0,f'{sequence.get_name()} start/stop displacement remains: {sway} cm'
for field in ['relaxed_movement','combat_movement']:
    clips=profile.get_editor_property(field)
    for array_name in ['walk_start','walk_stop','run_start','run_stop']:
        array=clips.get_editor_property(array_name);assert len(array)==9 and all(array),field+'/'+array_name
    assert all(clips.get_editor_property('jump_'+phase) for phase in ['start','loop','end'])
for field in ['idle_to_combat','combat_to_idle','walk_to_combat','combat_to_walk','run_to_combat','combat_to_run']:
    assert profile.get_editor_property(field),field
for name in ['relaxed_blendspace','combat_blendspace']:
    blend=unreal.load_asset(setup[name]);assert len(blend.get_editor_property('sample_data'))==27
before=setup['attack_signature']
assert before['light']==[profile.get_ranged_stage(False,i).montage.get_path_name() for i in range(profile.get_ranged_stage_count(False))]
if 'heavy_stages' in before:
    assert before['heavy_stages']==[profile.get_ranged_stage(True,i).montage.get_path_name() for i in range(profile.get_ranged_stage_count(True))]
    assert before['stage_settings']==[str(s) for s in list(profile.ranged_light_stages)+list(profile.ranged_heavy_stages)]
assert before['heavy']==profile.get_editor_property('ranged_heavy_montage').get_path_name()
assert before['attack_speed']==profile.get_editor_property('attack_speed_multiplier')
assert before['heavy_pierces']==profile.get_editor_property('ranged_heavy_attack').get_editor_property('pierce_enemies')
for montage in [profile.get_ranged_stage(False,i).montage for i in range(profile.get_ranged_stage_count(False))]:
    assert str(unreal.AscendMeleeEditorLibrary.get_montage_slot(montage))=='RangedSlot'
    timing=unreal.AscendMeleeEditorLibrary.get_ranged_timing(montage)
    assert 0<timing.x<timing.y<timing.z<montage.get_play_length()
heavy=profile.get_editor_property('ranged_heavy_montage')
assert str(unreal.AscendMeleeEditorLibrary.get_montage_slot(heavy))=='RangedSlot'
heavy_release=unreal.AscendMeleeEditorLibrary.get_ranged_timing(heavy).x
assert 0<=heavy_release<heavy.get_play_length()
if 'heavy_release' in before:
    assert abs(heavy_release-before['heavy_release'])<.001,'Authored heavy release timing changed'
saber=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
assert saber.get_editor_property('locomotion_anim_class')==unreal.EditorAssetLibrary.load_blueprint_class('/Game/Combat/Melee/Locomotion/ABP_Saber_Manny')
(saved/'ArcherStatesVerification.json').write_text(json.dumps({'status':'complete','sequences':len(setup['sequences']),
    'max_foot_ik_position_error_cm':position_error,'max_foot_ik_rotation_error_degrees':rotation_error,
    'attacks_preserved':True,'max_loop_pelvis_seam_cm':max_loop_seam,'max_loop_horizontal_sway_cm':max_loop_sway},indent=2))
unreal.log('ARCHER_STATES_VERIFIED')
