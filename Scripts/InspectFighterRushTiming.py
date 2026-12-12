import unreal,json,math
from pathlib import Path
root='/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence/11_Combo_04/Combo_04-'
clips=[]
for i in range(1,5):
    seq=unreal.load_asset(root+str(i)+'_Seq')
    frames=[]
    for frame in range(round(seq.get_play_length()*30)+1):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,frame/30,unreal.AnimPoseEvaluationOptions())
        bones={}
        for name in ['root','pelvis','hand_l','hand_r','foot_l','foot_r','head']:
            t=unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
            bones[name]={'p':[t.translation.x,t.translation.y,t.translation.z],'q':[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w]}
        frames.append({'t':frame/30,'bones':bones})
    clips.append({'path':seq.get_path_name(),'frames':frames})
Path(unreal.Paths.project_saved_dir(),'FighterRushTiming.json').write_text(json.dumps(clips))
unreal.log('FIGHTER_RUSH_TIMING_SAMPLED')
