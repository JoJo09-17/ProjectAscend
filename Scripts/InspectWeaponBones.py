import unreal,json
from pathlib import Path
rows={}
for style,path in [('Saber','/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack/01_Combo_Attack_01/Combo_Attack_01_01_Seq'),('Archer','/Game/ArtAsset/Animations/Archer/Animation/Sequence/02_Attack/05_Combo_Attack_05/AS_Combo_Attack_05_01_Seq')]:
    a=unreal.load_asset(path)
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(a,.2,unreal.AnimPoseEvaluationOptions())
    names=unreal.AnimPoseExtensions.get_bone_names(pose)
    entries=[]
    for name in names:
        if any(s in str(name).lower() for s in ['weapon','bow','arrow','holder']):
            bone=unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
            entry={'bone':str(name),'hands':{}}
            for hand in ['hand_r','hand_l','spine_03']:
                parent=unreal.AnimPoseExtensions.get_bone_pose(pose,hand,unreal.AnimPoseSpaces.WORLD)
                t=unreal.MathLibrary.make_relative_transform(bone,parent)
                entry['hands'][hand]={'location':[t.translation.x,t.translation.y,t.translation.z],'rotation':[t.rotation.rotator().pitch,t.rotation.rotator().yaw,t.rotation.rotator().roll]}
            entries.append(entry)
    rows[style]=entries
Path(unreal.Paths.project_saved_dir(),'WeaponBoneOffsets.json').write_text(json.dumps(rows,indent=2))
