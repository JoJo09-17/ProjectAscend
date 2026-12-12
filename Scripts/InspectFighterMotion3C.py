import unreal,json,math
from pathlib import Path
root=Path(unreal.Paths.project_dir())
roles=json.loads((root/'Saved/FantasyRoleAnimationMap.json').read_text())
role=next(r for r in roles if r['role']=='Fighter')
profile=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Fighter').get_editor_property('combat_profile')
registry=unreal.AssetRegistryHelpers.get_asset_registry()
opts=unreal.AnimPoseEvaluationOptions();opts.set_editor_property('incorporate_root_motion_into_pose',True)
report={'profile':profile.get_path_name(),'mesh':role['mesh'],'attacks':[],'locomotion':[]}
def sample(seq,t,bones):
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,opts)
    out={}
    for b in bones:
        v=unreal.AnimPoseExtensions.get_bone_pose(pose,b,unreal.AnimPoseSpaces.WORLD)
        out[b]={'p':[v.translation.x,v.translation.y,v.translation.z],'q':[v.rotation.x,v.rotation.y,v.rotation.z,v.rotation.w]}
    return out
for kind in ['light_attacks','heavy_attacks']:
    for a in profile.get_editor_property(kind):
        m=a.get_editor_property('montage')
        dependencies=registry.get_dependencies(m.get_path_name().split('.')[0],unreal.AssetRegistryDependencyOptions())
        sequences=[unreal.load_asset(str(p)) for p in dependencies if str(p).startswith(role['folder'])]
        seq=next(x for x in sequences if isinstance(x,unreal.AnimSequence))
        n=round(seq.get_play_length()*30)
        report['attacks'].append({'kind':kind,'montage':m.get_path_name(),'sequence':seq.get_path_name(),'frames':[dict(t=min(i/30,seq.get_play_length()),pose=sample(seq,min(i/30,seq.get_play_length()),['root','pelvis','hand_l','hand_r','foot_l','foot_r','ik_foot_l','ik_foot_r'])) for i in range(n+1)]})
for old,new in role['animation_remap'].items():
    if not (('Loop' in old and ('Walk' in old or 'Run' in old)) or 'Dodge' in old):continue
    seq=unreal.load_asset(new)
    if not isinstance(seq,unreal.AnimSequence):continue
    frames=[sample(seq,seq.get_play_length()*i/8,['root','pelvis','foot_l','foot_r','ik_foot_l','ik_foot_r']) for i in range(9)]
    p0=frames[0]['pelvis']['p']; pe=frames[-1]['pelvis']['p']
    drift=max(math.dist(f['pelvis']['p'][:2],p0[:2]) for f in frames)
    ikerr=max(math.dist(f['foot_'+side]['p'],f['ik_foot_'+side]['p']) for f in frames for side in ['l','r'])
    rot=max(2*math.degrees(math.acos(min(1,abs(sum(a*b for a,b in zip(f['foot_'+side]['q'],f['ik_foot_'+side]['q'])))))) for f in frames for side in ['l','r'])
    report['locomotion'].append({'sequence':new,'pelvis_travel':drift,'seam':math.dist(p0[:2],pe[:2]),'ik_error':ikerr,'ik_degrees':rot})
(root/'Saved/FighterMotion3CBefore.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('FIGHTER_MOTION_AUDITED',report['profile'],len(report['attacks']),len(report['locomotion']))
