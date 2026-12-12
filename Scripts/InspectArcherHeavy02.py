import unreal,json
from pathlib import Path
report=[]
root='/Game/ArtAsset/Animations/Archer/Animation/Sequence/02_Attack/02_Combo_Attack_02'
for i in range(1,5):
    seq=unreal.load_asset(f'{root}/AS_Combo_Attack_02_{i:02}_Seq')
    assert seq
    samples=[]
    for frame in range(int(seq.get_play_length()*30)+1):
        t=min(frame/30,seq.get_play_length())
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
        left=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_l',unreal.AnimPoseSpaces.WORLD).translation
        right=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD).translation
        samples.append([round(t,3),round((right-left).length(),2)])
    report.append({'stage':i,'length':seq.get_play_length(),'hand_distance':samples})
Path(unreal.Paths.project_saved_dir(),'ArcherHeavy02Source.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report))
