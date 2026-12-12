import unreal
root = '/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon'
for p in unreal.EditorAssetLibrary.list_assets(root, recursive=True):
    if '/Animations/' in p and any(x in p for x in ['Walk_Forward','Run_Forward','Trot_Forward','WalkBack.', 'Attack_', 'Idle', 'Stun', 'Death_02.', 'Damage_Front']):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.AnimSequence):
            print('DRAGON_ANIM', a.get_name(), a.get_play_length(), a.get_editor_property('skeleton').get_path_name())
mesh = unreal.load_asset(root+'/Meshes/SK_Elemental_Dragon_Toon')
print('DRAGON_MESH', mesh.get_bounds())
print('DRAGON_SKELETON', mesh.skeleton.get_path_name())
seq = unreal.load_asset(root+'/Animations/In_Place/El_IP_Walk_Forward')
names = unreal.AnimationLibrary.get_animation_track_names(seq)
print('DRAGON_BONES', names)
opts = unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
for name in ['El_IP_Walk_Forward','El_IP_Run_Forward','El_IP_Trot_Forward','El_IP_WalkBack']:
    seq = unreal.load_asset(root+'/Animations/In_Place/'+name)
    for t in [0,seq.get_play_length()*.25,seq.get_play_length()*.5,seq.get_play_length()*.75,seq.get_play_length()]:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,opts)
        print('DRAGON_POSE',name,t,[(str(n),str(unreal.AnimPoseExtensions.get_bone_pose(pose,n,unreal.AnimPoseSpaces.WORLD))) for n in list(names)[:4]])
