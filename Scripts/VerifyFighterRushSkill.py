import unreal,json,math
from pathlib import Path
saved=Path(unreal.Paths.project_saved_dir())
setup=json.loads((saved/'FighterRushSetup.json').read_text())
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
skill=profile.fighter_skill1
assert skill and len(skill.stages)==4
assert str(skill.input_tag.get_editor_property('tag_name'))=='InputTag.Ability.Slot3'
assert skill.required_presses>=2 and skill.max_press_gap>0 and skill.entry_grace_time>0
assert skill.rush_feedback.rumble_intensity>0 and skill.rush_feedback.shake_location_amplitude>0
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
lib=unreal.AscendMeleeEditorLibrary
options=unreal.AnimPoseEvaluationOptions()
errors=[]
for i,row in enumerate(setup['sequences']):
    seq=unreal.load_asset(row['target']); montage=skill.stages[i].montage
    assert seq.get_editor_property('enable_root_motion') and seq.get_editor_property('force_root_lock')
    assert seq.get_editor_property('skeleton')==target.get_editor_property('skeleton')
    assert str(lib.get_montage_slot(montage))=='MeleeSlot'
    assert lib.get_melee_window_count(montage)==[1,3,17,1][i]
    pos_error=rot_error=0
    times={phase*seq.get_play_length() for phase in [0,.125,.25,.375,.5,.625,.75,.875,1]}
    # Incommensurate samples exercise interpolation instead of only stored keys.
    times.update(k/61+.0037 for k in range(int(seq.get_play_length()*61)) if k/61+.0037<seq.get_play_length())
    assert seq.get_editor_property('number_of_sampled_keys')==round(seq.get_play_length()*240)+1
    for time in sorted(times):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,time,options)
        for side in ['l','r']:
            a=unreal.AnimPoseExtensions.get_bone_pose(pose,'foot_'+side,unreal.AnimPoseSpaces.WORLD)
            b=unreal.AnimPoseExtensions.get_bone_pose(pose,'ik_foot_'+side,unreal.AnimPoseSpaces.WORLD)
            distance=(a.translation-b.translation).length()
            dot=abs(sum(getattr(a.rotation,k)*getattr(b.rotation,k) for k in ['x','y','z','w']))
            angle=math.degrees(2*math.acos(min(1,dot)))
            assert distance<1 and angle<2,(i,time,side,distance,angle)
            pos_error=max(pos_error,distance);rot_error=max(rot_error,angle)
    errors.append({'stage':i+1,'max_ik_error_cm':pos_error,'max_ik_angle_deg':rot_error})
loop_seq=unreal.load_asset(setup['sequences'][2]['target'])
poses=[unreal.AnimPoseExtensions.get_anim_pose_at_time(loop_seq,t,options) for t in [setup['loop_start'],setup['loop_end']]]
seam=0
for bone in ['pelvis','hand_l','hand_r','foot_l','foot_r']:
    a,b=[unreal.AnimPoseExtensions.get_bone_pose(p,bone,unreal.AnimPoseSpaces.WORLD) for p in poses]
    distance=(a.translation-b.translation).length()
    assert distance<1,(bone,distance)
    seam=max(seam,distance)
context=unreal.load_asset('/Game/Input/IMC_Default')
mapped=[m.action.get_name() for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if str(m.key.get_editor_property('key_name'))=='Gamepad_RightTriggerAxis']
assert mapped==['IA_GamepadSkill3'],mapped
(saved/'FighterRushVerification.json').write_text(json.dumps({'status':'complete','ik':errors,'loop_pose_seam_cm':seam,'rt':mapped},indent=2))
unreal.log('FIGHTER_RUSH_SKILL_VERIFIED')
