import unreal,json
from pathlib import Path
rows=[]
for name in ['Archer_AS_Idle_Seq','Archer_AS_Walk_F_0_Loop_Seq','Archer_AS_Run_F_0_Loop_Seq','Archer_AS_Run_Combat_F_0_Loop_Seq','Archer_AS_Run_F_0_Start_Seq']:
    seq=unreal.load_asset('/Game/Combat/Ranged/Locomotion/Manny/'+name);assert seq
    samples=[]
    for phase in [0,.25,.5,.75,1]:
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,seq.get_play_length()*phase,unreal.AnimPoseEvaluationOptions())
        row={'phase':phase}
        for bone in ['root','pelvis','foot_l','foot_r']:
            p=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD).translation
            row[bone]=[p.x,p.y,p.z]
        samples.append(row)
    rows.append({'sequence':name,'samples':samples})
Path(unreal.Paths.project_saved_dir(),'ArcherLocomotionDrift.json').write_text(json.dumps(rows,indent=2))
unreal.log(json.dumps(rows))
for path in ['/Game/Blueprints/BP_AscendPlayerCharacter','/Game/Blueprints/AI/BP_Archer']:
    cdo=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    movement=cdo.get_component_by_class(unreal.CharacterMovementComponent)
    unreal.log(f'ARCHER_MOVEMENT_CONFIG {path} max_walk_speed={movement.get_editor_property("max_walk_speed")}')
