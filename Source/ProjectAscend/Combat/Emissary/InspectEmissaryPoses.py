import unreal
r='/Game/ArtAsset/Character/Monster/T2/EarthElemental/Animations/EarthElemental_Anim_'
o=unreal.AnimPoseEvaluationOptions(); o.set_editor_property('evaluation_type',unreal.AnimDataEvalType.RAW)
for clip in ['idle','attack','Attack01','Spell']:
    s=unreal.load_asset(r+clip)
    for time in ([0] if clip=='idle' else [.5,.8,1.,1.2,1.5]):
        p=unreal.AnimPoseExtensions.get_anim_pose_at_time(s,time,o)
        print(clip,time,{b:str(unreal.AnimPoseExtensions.get_bone_pose(p,b,unreal.AnimPoseSpaces.WORLD).translation) for b in ['Head','Jaw','Hand_R','Hand_L']})
