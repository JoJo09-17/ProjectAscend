"""Saber RT: Katana uppercut -> spin start -> looping spin -> authored recovery."""
import unreal,json
from pathlib import Path
EA=unreal.EditorAssetLibrary;lib=unreal.AscendMeleeEditorLibrary
root='/Game/Combat/Saber/Skills/Spin'
source_root='/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/'
sources=['12_Attack_Up/AS_Attack_Up_Floor_To_Air_02_V02_Seq','11_Attack_Air_to_Floor_03/AS_Attack_Air_to_Floor_03_Start_V02_Seq','11_Attack_Air_to_Floor_03/AS_Attack_Air_to_Floor_03_Loop_V02_Seq','11_Attack_Air_to_Floor_03/AS_Attack_Air_to_Floor_03_End_V02_Seq']
transitions=[1.10,.12,-1,-1]
source=unreal.load_asset('/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequins/Meshes/SKM_Manny_Simple')
target=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rtg=unreal.load_asset('/Game/Combat/Melee/Rigs/RTG_Katana_Manny')
assert source and target and rtg
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
ordinary=[s.export_text() for s in list(profile.light_attacks)+list(profile.heavy_attacks)]
tools=unreal.AssetToolsHelpers.get_asset_tools();stages=[];report={'stages':[]}
for i,relative in enumerate(sources):
    original=unreal.load_asset(source_root+relative);assert original
    dest=root+'/Manny/SaberSpin_'+original.get_name()
    seq=unreal.load_asset(dest)
    if not seq:
        assets=unreal.IKRetargetBatchOperation.duplicate_and_retarget([EA.find_asset_data(original.get_path_name())],source,target,rtg,prefix='SaberSpin_',include_referenced_assets=False,overwrite_existing_files=False)
        assert len(assets)==1
        seq=assets[0].get_asset();assert EA.rename_asset(seq.get_path_name(),dest)
        # Preserve intentional pelvis sway in the stationary entry/loop/recovery.
        seq.set_editor_property('enable_root_motion',True)
        seq.set_editor_property('force_root_lock',True)
        seq.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert lib.refine_fighter_skill_foot_ik(seq,240)
        assert EA.save_loaded_asset(seq,False)
    if i==0:
        # This retargeter transfers source root travel into pelvis. Restore the authored
        # root track and compensate its children before extraction drives the capsule.
        assert lib.restore_authored_root_motion(seq,original)
        assert EA.save_loaded_asset(seq,False)
    name='AM_Manny_Saber_Skill1_%02d'%(i+1)
    if i==0:name='AM_Manny_Saber_Skill1_FloorToAir'
    montage=unreal.load_asset(root+'/Montages/'+name)
    if not montage:
        factory=unreal.AnimMontageFactory();factory.set_editor_property('source_animation',seq);factory.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
        montage=tools.create_asset(name,root+'/Montages',unreal.AnimMontage,factory)
    assert lib.set_montage_slot(montage,'MeleeSlot')
    windows=[[(.10,.60)],[(.015,.10)],[(.01,.14)],[(.02,.16)]][i]
    assert lib.set_fighter_skill_windows(montage,[unreal.Vector2D(*v) for v in windows])
    if i<2:assert lib.set_skill_transition_time(montage,transitions[i])
    if i==2:assert lib.set_fighter_rush_sections(montage,0,montage.get_play_length())
    for prop in ['blend_in','blend_out']:
        blend=montage.get_editor_property(prop);blend.set_editor_property('blend_time',[.08,.04,.025,.07][i]);montage.set_editor_property(prop,blend)
    assert EA.save_loaded_asset(montage,False)
    stage=unreal.AscendMeleeAttack()
    for key,val in dict(montage=montage,damage=[16,5,6,22][i],damage_multiplier=1,play_rate=1,hit_feedback_scale=[1,.5,.45,1.2][i],combo_transition_time=transitions[i]).items():stage.set_editor_property(key,val)
    stages.append(stage);report['stages'].append({'source':original.get_path_name(),'sequence':seq.get_path_name(),'montage':montage.get_path_name(),'length':seq.get_play_length()})
skill=unreal.load_asset(root+'/DA_Saber_Spin')
if not skill:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.AscendFighterSkillProfile)
    skill=tools.create_asset('DA_Saber_Spin',root,unreal.AscendFighterSkillProfile,factory)
    skill.set_editor_property('rush_energy_cost_per_punch',5)
skill.set_editor_property('stages',stages)
skill.set_editor_property('cooldown_seconds',5.)
skill.set_editor_property('enable_rush_tracking',False)
skill.set_editor_property('use_airborne_root_motion',True)
skill.set_editor_property('enable_area_hitboxes',True)
skill.set_editor_property('spin_hitbox_half_extent',unreal.Vector(320,320,320))
skill.set_editor_property('spin_hitbox_offset',unreal.Vector(0,0,-180))
skill.set_editor_property('finisher_hitbox_half_extent',unreal.Vector(450,450,160))
skill.set_editor_property('pull_radius',600)
skill.set_editor_property('pull_vertical_reach',650)
skill.set_editor_property('pull_speed',450)
skill.set_editor_property('pull_acceleration',4000)
skill.set_editor_property('pull_stop_radius',100)
skill.set_editor_property('finisher_push_speed',900)
for prop,name,strength,radius in [('spin_wind','DA_Saber_Spin_Inward',-3500,700)]:
    motor=unreal.load_asset(root+'/'+name)
    if not motor:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.AscendWindMotorProfile)
        motor=tools.create_asset(name,root,unreal.AscendWindMotorProfile,factory)
    for key,value in dict(motor_type=unreal.AscendWindMotorType.OMNI,shape=unreal.AscendWindMotorShape.SPHERE,strength=strength,radius=radius,edge_falloff=.3).items():motor.set_editor_property(key,value)
    assert EA.save_loaded_asset(motor,False)
    skill.set_editor_property(prop,motor)
skill.set_editor_property('max_press_gap',.35)
skill.set_editor_property('entry_grace_time',.35)
skill.set_editor_property('required_presses',2)
assert EA.save_loaded_asset(skill,False)
profile.set_editor_property('saber_skill1',skill)
assert ordinary==[s.export_text() for s in list(profile.light_attacks)+list(profile.heavy_attacks)]
assert EA.save_loaded_asset(profile,False)
report['skill']=skill.get_path_name();report['ordinary_combos_preserved']=True
Path(unreal.Paths.project_saved_dir(),'SaberSpinSetup.json').write_text(json.dumps(report,indent=2))
print('SABER_SPIN_CONFIGURED',report)
exec(compile(Path(__file__).with_name('ConfigureSaberDirectionalWind.py').read_text(encoding='utf-8'),str(Path(__file__).with_name('ConfigureSaberDirectionalWind.py')),'exec'))
