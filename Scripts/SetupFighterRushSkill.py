"""Author Combo_04 as Fighter's RT rush skill, preserving ordinary combo tuning."""
import unreal,json
from pathlib import Path
EA=unreal.EditorAssetLibrary
lib=unreal.AscendMeleeEditorLibrary
root='/Game/Combat/Fighter/Skills/Rush'
source_root='/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence/11_Combo_04'
def load(path):
    obj=unreal.load_asset(path); assert obj,path; return obj
profile=load('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
def ordinary_signature():
    fields=['damage','damage_multiplier','play_rate','combo_transition_time','hit_feedback_scale',
            'blink_behind_locked_target','blink_behind_distance','blink_max_target_range']
    return [dict(montage=s.montage.get_path_name(),**{p:s.get_editor_property(p) for p in fields})
            for s in list(profile.light_attacks)+list(profile.heavy_attacks)]
ordinary_before=ordinary_signature()
source=load('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
target=load('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rtg=load('/Game/Combat/Fighter/Rigs/RTG_Fighter_Manny')
tools=unreal.AssetToolsHelpers.get_asset_tools()
montages=[]
report={'sequences':[]}
for i in range(1,5):
    original=load(source_root+'/Combo_04-'+str(i)+'_Seq')
    dest=root+'/Manny/FighterRush_'+original.get_name()
    seq=unreal.load_asset(dest) if EA.does_asset_exist(dest) else None
    if not seq:
        results=unreal.IKRetargetBatchOperation.duplicate_and_retarget([EA.find_asset_data(original.get_path_name())],source,target,rtg,prefix='FighterRush_',include_referenced_assets=False,overwrite_existing_files=False)
        assert len(results)==1
        seq=results[0].get_asset(); assert EA.rename_asset(seq.get_path_name(),dest)
        assert lib.bake_pelvis_root_motion(seq)
        seq.set_editor_property('enable_root_motion',True)
        seq.set_editor_property('force_root_lock',True)
        seq.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert lib.refine_fighter_skill_foot_ik(seq,240)
        assert EA.save_loaded_asset(seq,only_if_is_dirty=False)
    name='AM_Manny_Fighter_Skill1_%02d'%i
    path=root+'/Montages/'+name
    montage=unreal.load_asset(path) if EA.does_asset_exist(path) else None
    if not montage:
        factory=unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation',seq)
        factory.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
        montage=tools.create_asset(name,root+'/Montages',unreal.AnimMontage,factory)
        assert lib.set_montage_slot(montage,'MeleeSlot')
        if i==3:
            # Punch peaks alternate every two frames; loop boundaries lie between windows.
            windows=[unreal.Vector2D(frame/30-.018,.038) for frame in range(5,38,2)]
            assert lib.set_fighter_rush_sections(montage,14/30,38/30)
        else:
            authored={1:[(.16,.095)],2:[(.10,.12),(.28,.12),(.43,.10)],4:[(.025,.16)]}
            windows=[unreal.Vector2D(*pair) for pair in authored[i]]
        assert lib.set_fighter_skill_windows(montage,windows)
        for prop in ['blend_in','blend_out']:
            blend=montage.get_editor_property(prop); blend.set_editor_property('blend_time',.08); montage.set_editor_property(prop,blend)
        assert EA.save_loaded_asset(montage,only_if_is_dirty=False)
    montages.append(montage)
    report['sequences'].append({'source':original.get_path_name(),'target':seq.get_path_name()})
da_path=root+'/DA_Fighter_Rush'
skill=unreal.load_asset(da_path) if EA.does_asset_exist(da_path) else None
if not skill:
    factory=unreal.DataAssetFactory(); factory.set_editor_property('data_asset_class',unreal.AscendFighterSkillProfile)
    skill=tools.create_asset('DA_Fighter_Rush',root,unreal.AscendFighterSkillProfile,factory)
    stages=[]
    for i,m in enumerate(montages):
        stage=unreal.AscendMeleeAttack()
        stage.set_editor_property('montage',m)
        stage.set_editor_property('damage',[16,12,3,30][i])
        stage.set_editor_property('damage_multiplier',1)
        stage.set_editor_property('play_rate',1)
        stage.set_editor_property('hit_feedback_scale',[1,.8,.35,1.2][i])
        stage.set_editor_property('combo_transition_time',[10/30,24/30,-1,-1][i])
        stages.append(stage)
    skill.set_editor_property('stages',stages)
    assert EA.save_loaded_asset(skill,only_if_is_dirty=False)
assert [s.montage for s in skill.stages]==montages
profile.set_editor_property('fighter_skill1',skill)
assert ordinary_before==ordinary_signature()
assert EA.save_loaded_asset(profile,only_if_is_dirty=False)
report.update({'status':'complete','skill':skill.get_path_name(),'montages':[m.get_path_name() for m in montages],
    'loop_start':14/30,'loop_end':38/30,'ordinary_combos_preserved':True})
Path(unreal.Paths.project_saved_dir(),'FighterRushSetup.json').write_text(json.dumps(report,indent=2))
unreal.log('FIGHTER_RUSH_SKILL_CONFIGURED')
