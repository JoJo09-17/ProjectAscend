import unreal,json,math
from pathlib import Path
root=Path(unreal.Paths.project_dir());roles=json.loads((root/'Saved/FantasyRoleConfiguration.json').read_text())
reports=[]
def fields(obj):
    for n in dir(obj):
        if n.startswith('_'):continue
        try:v=obj.get_editor_property(n)
        except Exception:continue
        yield n,v
def events(asset):
    return [(str(e.notify_name),unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e),
       unreal.AnimationLibrary.get_anim_notify_event_duration(e),e.notify.get_class().get_path_name() if e.notify else None,
       e.notify_state_class.get_class().get_path_name() if e.notify_state_class else None)
       for e in unreal.AnimationLibrary.get_animation_notify_events(asset)]
for role in roles:
    reverse={v.split('.')[0]:k for k,v in role['animation_remap'].items()}
    reverse.update({v.split('.')[0]:k for k,v in role['data_remap'].items()})
    def canonical(v):
        if isinstance(v,unreal.Object):
            p=v.get_path_name().split('.')[0]
            return reverse.get(p,p)
        if isinstance(v,unreal.Array):return [canonical(x) for x in v]
        if isinstance(v,unreal.StructBase):return {n:canonical(x) for n,x in fields(v)}
        if isinstance(v,(bool,int,float,str)) or v is None:return v
        return str(v).removeprefix('Gameplay_') if isinstance(v,unreal.Name) else str(v)
    for src,dst in role['data_remap'].items():
        a={n:canonical(v) for n,v in fields(unreal.load_asset(src))}
        b={n:canonical(v) for n,v in fields(unreal.load_asset(dst))}
        assert a==b,('Profile data changed',src,[k for k in a if a[k]!=b.get(k)])
    opts=unreal.AnimPoseEvaluationOptions();opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.COMPRESSED)
    opts.set_editor_property('incorporate_root_motion_into_pose',True)
    r={'name':role['name'],'sequences':0,'montages':0,'max_foot_ik_cm':0,'max_foot_ik_deg':0,'max_root_difference_cm':0,'loops':[],'ik_refinement':{}}
    for src,dst in role['animation_remap'].items():
        a=unreal.load_asset(src);b=unreal.load_asset(dst)
        if isinstance(a,(unreal.AnimSequence,unreal.AnimMontage)):
            assert events(a)==events(b),('Notify mismatch',dst)
            assert abs(a.get_play_length()-b.get_play_length())<.002,dst
        if isinstance(a,unreal.AnimMontage):r['montages']+=1
        if not isinstance(a,unreal.AnimSequence):continue
        r['sequences']+=1;pelvis=[]
        for fraction in [0,.173,.25,.5,.731,.75,1]:
            t=b.get_play_length()*fraction
            p=unreal.AnimPoseExtensions.get_anim_pose_at_time(b,t,opts)
            sp=unreal.AnimPoseExtensions.get_anim_pose_at_time(a,t,opts)
            bone=lambda pose,name:unreal.AnimPoseExtensions.get_bone_pose(pose,name,unreal.AnimPoseSpaces.WORLD)
            root_delta=(bone(p,'root').translation-bone(sp,'root').translation).length()
            r['max_root_difference_cm']=max(r['max_root_difference_cm'],root_delta)
            assert root_delta<.05,(dst,'root motion mismatch',root_delta)
            pelvis.append(bone(p,'pelvis').translation)
            torso=(bone(p,'head').translation-bone(p,'pelvis').translation).length()
            assert 30<torso<120,(dst,'invalid animated body scale',torso)
            for side in ['l','r']:
                foot=bone(p,'foot_'+side);ik=bone(p,'ik_foot_'+side)
                error=(foot.translation-ik.translation).length()
                dot=abs(sum(getattr(foot.rotation,k)*getattr(ik.rotation,k) for k in 'xyzw'))
                angle=math.degrees(2*math.acos(min(1,dot)))
                assert math.isfinite(error),(dst,error)
                if error>1 or angle>2:
                    r['ik_refinement'][dst]=max(error,r['ik_refinement'].get(dst,0))
                r['max_foot_ik_cm']=max(r['max_foot_ik_cm'],error);r['max_foot_ik_deg']=max(r['max_foot_ik_deg'],angle)
        if 'Loop' in a.get_name() and any(w in a.get_name() for w in ['Walk','Run']) and not a.get_editor_property('enable_root_motion'):
            travel=(pelvis[-1]-pelvis[0]).length()
            assert travel<5,(dst,'pelvis loop discontinuity',travel)
            r['loops'].append({'sequence':dst,'pelvis_end_distance_cm':travel})
    reports.append(r)
status='needs_ik_refinement' if any(r['ik_refinement'] for r in reports) else 'complete'
(root/'Saved/FantasyRoleAssetVerification.json').write_text(json.dumps({'status':status,'roles':reports},indent=2))
print('FANTASY_ROLE_ASSETS_VERIFIED',json.dumps([{k:v for k,v in r.items() if k!='loops'} for r in reports]))

