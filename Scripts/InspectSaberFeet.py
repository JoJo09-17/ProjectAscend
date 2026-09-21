import unreal,json
from pathlib import Path
rows=[]
for path in ['/Game/Combat/Melee/Locomotion/Manny/Saber_Idle_Combat_Seq','/Game/Combat/Melee/Locomotion/Manny/Saber_Walk_Combat_Loop_F_0_Seq','/Game/Combat/Melee/Locomotion/Manny/Saber_Run_Combat_Loop_F_0_Seq','/Game/Characters/Mannequins/Animations/Manny/MM_Run_Fwd']:
    sequence=unreal.load_asset(path)
    if not sequence: continue
    samples=[]
    for fraction in [0,.25,.5,.75]:
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence,sequence.get_play_length()*fraction,unreal.AnimPoseEvaluationOptions())
        sample={'phase':fraction,'bones':{}}
        for name in ['root','pelvis','foot_l','foot_r','ik_foot_root','ik_foot_l','ik_foot_r']:
            t=unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
            sample['bones'][name]=[t.translation.x,t.translation.y,t.translation.z]
        samples.append(sample)
    rows.append({'sequence':path,'samples':samples})
Path(unreal.Paths.project_saved_dir(),'SaberFeetInspection.json').write_text(json.dumps(rows,indent=2))
