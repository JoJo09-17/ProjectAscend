"""Check compressed retargeted movement, shot notifications, weapon sockets and planted charge poses."""
from pathlib import Path
import json, math, unreal
root=Path(unreal.Paths.project_dir())
report_dir=root/'Saved/AzureArcher'
role=json.loads((report_dir/'FantasyRoleConfiguration.json').read_text())[0]
profile=unreal.load_asset(role['profile'])
mesh=unreal.load_asset(role['mesh'])
opts=unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.COMPRESSED)
opts.set_editor_property('incorporate_root_motion_into_pose',True)
record={'sequences':0,'montages':0,'ik_cm':0.,'ik_deg':0.,'loop_seam_cm':0.,'charge_foot_drift_cm':0.}
for attachment in profile.weapon_attachments:
    assert mesh.find_socket(attachment.bone) if hasattr(mesh,'find_socket') else attachment.bone in [mesh.get_socket_by_index(i).socket_name for i in range(mesh.num_sockets())]
for src,dst in role['animation_remap'].items():
    a=unreal.load_asset(dst)
    if isinstance(a,unreal.AnimMontage):
        original=unreal.load_asset(src)
        lib=unreal.AscendMeleeEditorLibrary
        assert list(lib.get_ranged_release_times(original))==list(lib.get_ranged_release_times(a)),dst
        assert lib.get_montage_slot(original)==lib.get_montage_slot(a),dst
        record['montages']+=1
    if not isinstance(a,unreal.AnimSequence):continue
    record['sequences']+=1
    assert a.get_editor_property('skeleton')==mesh.get_editor_property('skeleton')
    pelvis=[]; feet=[]
    for n in range(9):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(a,min(a.get_play_length()-.00001,n*a.get_play_length()/8),opts)
        def bone(name):return unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
        pelvis.append(bone('pelvis').translation)
        feet.append([bone('foot_'+side).translation for side in ('l','r')])
        assert 28<(bone('head').translation-pelvis[-1]).length()<125,(dst,'body scale')
        for side in ('l','r'):
            foot,ik=bone('foot_'+side),bone('ik_foot_'+side)
            dist=(foot.translation-ik.translation).length()
            dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
            angle=math.degrees(2*math.acos(min(dot,1)))
            record['ik_cm']=max(record['ik_cm'],dist); record['ik_deg']=max(record['ik_deg'],angle)
            assert dist<1.5 and angle<2.5,(dst,n,dist,angle)
    if 'Loop' in src and ('Walk' in src or 'Run' in src):
        seam=(pelvis[-1]-pelvis[0]).length();record['loop_seam_cm']=max(record['loop_seam_cm'],seam)
        assert seam<5,(dst,seam)
    if 'AS_FinisherCharge' in src:
        drift=max((p-q).length() for sample in feet for p,q in zip(sample,feet[0]))
        record['charge_foot_drift_cm']=max(record['charge_foot_drift_cm'],drift)
        assert drift<1,(dst,drift)
(report_dir/'MotionVerification.json').write_text(json.dumps(record,indent=2))
print('AZURE_ARCHER_MOTION_VERIFIED',record)
