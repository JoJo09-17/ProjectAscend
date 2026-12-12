import unreal
for p in ['/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/12_Attack_Up/AS_Attack_Up_Floor_To_Air_02_V02_Seq','/Game/Combat/Saber/Skills/Spin/Manny/SaberSpin_AS_Attack_Up_Floor_To_Air_02_V02_Seq']:
    seq=unreal.load_asset(p)
    for t in [0,.4,.6,.8,1.1]:
        opts=unreal.AnimPoseEvaluationOptions()
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,opts)
        print(p,t,[(b,str(unreal.AnimPoseExtensions.get_bone_pose(pose,b,unreal.AnimPoseSpaces.WORLD).translation)) for b in ['root','pelvis']])
