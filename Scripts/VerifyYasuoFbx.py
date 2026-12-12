"""Round-trip one exported FBX to ensure it contains changing bone poses."""
import bpy
bpy.ops.import_scene.fbx(filepath=r'D:/JoJoEngine/ProjectAscend/ThirdPartyAssets/Yasuo/FBX/A_Yasuo_run1.fbx')
rig = next(obj for obj in bpy.data.objects if obj.type == 'ARMATURE')
print('YASUO_FBX_ACTION', rig.animation_data.action.name if rig.animation_data and rig.animation_data.action else None)
for frame in (0, 5, 10, 15, 21):
    bpy.context.scene.frame_set(frame)
    print('YASUO_FBX_POSE', frame, tuple(round(x, 3) for x in rig.pose.bones['Pelvis'].matrix.translation))
