import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/'
report=[]
for folder in ['12_Attack_Up','11_Attack_Air_to_Floor_03']:
    for path in unreal.EditorAssetLibrary.list_assets(root+folder,True,False):
        seq=unreal.load_asset(path)
        if not isinstance(seq,unreal.AnimSequence):continue
        frames=[]
        for i in range(round(seq.get_play_length()*30)+1):
            t=i/30
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
            bones={}
            for name in ['root','pelvis','hand_r','hand_l','foot_l','foot_r','head']:
                v=unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
                bones[name]={'p':[v.translation.x,v.translation.y,v.translation.z],'q':[v.rotation.x,v.rotation.y,v.rotation.z,v.rotation.w]}
            frames.append({'t':t,'bones':bones})
        report.append({'path':path,'length':seq.get_play_length(),'skeleton':seq.get_editor_property('skeleton').get_path_name(),'frames':frames})
Path(unreal.Paths.project_saved_dir(),'SaberSpinSource.json').write_text(json.dumps(report))
print('SABER_SPIN_SOURCES',[(r['path'],r['length']) for r in report])
