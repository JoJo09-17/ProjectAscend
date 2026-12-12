"""Sample source rig movement and loop continuity for the imported run clips."""
import bpy
import json
import math

rig = bpy.data.objects['model']
rig.animation_data_clear()
rig.animation_data_create()
bone_names = [b.name for b in rig.data.bones if any(k in b.name.lower() for k in ('pelvis', 'hip', 'root'))]
report = {'root_like_bones': bone_names, 'clips': {}}
for short in ['idle1', 'run1', 'run1_out_loop', 'run_haste', 'attack1']:
    action = bpy.data.actions.get('yasuo_skin09_' + short + '_model')
    rig.animation_data.action = action
    rig.animation_data.action_slot = action.slots[0]
    first, last = action.frame_range
    frames = [first, first + (last-first)*0.25, first + (last-first)*0.5,
              first + (last-first)*0.75, last]
    clip = {}
    for name in bone_names:
        bone = rig.pose.bones[name]
        points = []
        for frame in frames:
            whole = math.floor(frame)
            bpy.context.scene.frame_set(whole, subframe=frame-whole)
            pos = bone.matrix.translation
            points.append([round(v, 3) for v in pos])
        clip[name] = points
    report['clips'][short] = {'frames': [round(f, 2) for f in frames], 'bones': clip}
print('YASUO_MOTION=' + json.dumps(report))
