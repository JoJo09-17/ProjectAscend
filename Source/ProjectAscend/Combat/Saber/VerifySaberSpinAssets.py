import unreal,json,math
from pathlib import Path
report=json.loads(Path(unreal.Paths.project_saved_dir(),'SaberSpinSetup.json').read_text())
results=[]
assert 'Floor_To_Air' in report['stages'][0]['source']
opener=unreal.load_asset(report['stages'][0]['sequence'])
root_heights=[];pelvis_offsets=[]
for t in [0,.2,.4,.6,.8,1.,1.1]:
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(opener,t,unreal.AnimPoseEvaluationOptions())
    root_z=unreal.AnimPoseExtensions.get_bone_pose(pose,'root',unreal.AnimPoseSpaces.WORLD).translation.z
    pelvis_z=unreal.AnimPoseExtensions.get_bone_pose(pose,'pelvis',unreal.AnimPoseSpaces.WORLD).translation.z
    root_heights.append(root_z);pelvis_offsets.append(pelvis_z-root_z)
assert root_heights[-1]-root_heights[0]>300,'Retarget lost vertical root motion'
assert max(pelvis_offsets)-min(pelvis_offsets)<60,'Ascent drifted into the pelvis'
def error(a,b):
    return (a.translation-b.translation).length(),math.degrees(2*math.acos(min(1,abs(sum(getattr(a.rotation,k)*getattr(b.rotation,k) for k in ['x','y','z','w'])))))
for row in report['stages']:
    seq=unreal.load_asset(row['sequence']);montage=unreal.load_asset(row['montage']);length=seq.get_play_length()
    opts=unreal.AnimPoseEvaluationOptions();distance=angle=0
    for time in sorted({0,length}|{min(length,k/61+.0037) for k in range(math.ceil(length*61))}):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,time,opts)
        for side in ['l','r']:
            a=unreal.AnimPoseExtensions.get_bone_pose(pose,'foot_'+side,unreal.AnimPoseSpaces.WORLD)
            b=unreal.AnimPoseExtensions.get_bone_pose(pose,'ik_foot_'+side,unreal.AnimPoseSpaces.WORLD)
            d,r=error(a,b);distance=max(distance,d);angle=max(angle,r)
    assert distance<1 and angle<2,(row['sequence'],distance,angle)
    assert unreal.AscendMeleeEditorLibrary.get_montage_slot(montage)=='MeleeSlot'
    assert unreal.AscendMeleeEditorLibrary.get_melee_window_count(montage)==1
    results.append({'sequence':row['sequence'],'ik_error_cm':distance,'ik_error_degrees':angle})
seq=unreal.load_asset(report['stages'][2]['sequence'])
poses=[unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions()) for t in [0,seq.get_play_length()]]
seams={}
for bone in ['root','pelvis','hand_l','hand_r','foot_l','foot_r']:
    a,b=[unreal.AnimPoseExtensions.get_bone_pose(p,bone,unreal.AnimPoseSpaces.WORLD) for p in poses]
    d,r=error(a,b);seams[bone]={'cm':d,'degrees':r}
    assert d<1 and r<2,(bone,d,r)
Path(unreal.Paths.project_saved_dir(),'SaberSpinAssetsVerification.json').write_text(json.dumps({'status':'passed','opener_root_heights':root_heights,'opener_pelvis_offsets':pelvis_offsets,'ik':results,'loop_seams':seams},indent=2))
print('SABER_SPIN_ASSETS_VERIFIED',results,seams)
