import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon'
report={}
seq=unreal.load_asset(root+'/Animations/Common/El_C_Fly_Stand')
pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,0,unreal.AnimPoseEvaluationOptions())
report['bones']=[str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
opts=unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.RAW)
for suffix in ['In_Place/El_IP_Take_Off','In_Place/El_IP_Land','Common/El_C_Fly_Stand','Common/El_C_Fly_Forward','Common/El_C_Fly_Hit_Recover','Common/El_C_Fly_Fall_Loop','Common/El_C_Fly_Fall_Death']:
    seq=unreal.load_asset(root+'/Animations/'+suffix)
    samples=[]
    for f in [0,.2,.4,.6,.8,1]:
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,seq.get_play_length()*f,opts)
        sample={}
        for b in ['root','cg','pelvis','head']:
            t=unreal.AnimPoseExtensions.get_bone_pose(pose,b,unreal.AnimPoseSpaces.WORLD)
            sample[b]=[round(t.translation.x,2),round(t.translation.y,2),round(t.translation.z,2)]
        samples.append(sample)
    report[suffix]={'length':seq.get_play_length(),'poses':samples}
for name in ['DA_Saber_Manny','DA_Fighter_Manny']:
    path='/Game/Combat/'+('Melee' if 'Saber' in name else 'Melee')+'/Profiles/'+name
    p=unreal.load_asset(path)
    if p: report[name]=str(p.get_editor_property('hit_reaction_material'))
bp=unreal.load_asset('/Game/Blueprints/AI/BP_ElementalDragon')
d=unreal.get_default_object(bp.generated_class())
actors=[d]+[a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.AscendElementalDragon)]
for a in actors:
    m=a.get_component_by_class(unreal.SkeletalMeshComponent)
    mats=[]
    for i in range(m.get_num_materials()):
        mat=m.get_material(i)
        mats.append({'path':mat.get_path_name(),'scalars':[str(n) for n in unreal.MaterialEditingLibrary.get_scalar_parameter_names(mat)],'vectors':[str(n) for n in unreal.MaterialEditingLibrary.get_vector_parameter_names(mat)]})
    report[a.get_name()]=mats
Path(unreal.Paths.project_saved_dir(),'DragonFlightInspection.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
