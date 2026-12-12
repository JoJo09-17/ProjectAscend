import unreal,json,math
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/FantasyRetargetPreview';out.mkdir(exist_ok=True)
roles=json.loads((root/'Saved/FantasyRoleAnimationMap.json').read_text());report=[]
for role in roles:
    mesh=unreal.load_asset(role['mesh']);mapping=role['animation_remap']
    samples=[]
    original_profile=unreal.load_asset(role['source_profile'])
    attack=original_profile.get_editor_property('light_attacks')[0].get_editor_property('montage')
    deps=unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(attack.get_path_name().split('.')[0],unreal.AssetRegistryDependencyOptions())
    attack_path=next(str(p) for p in deps if str(p) in mapping and isinstance(unreal.load_asset(str(p)),unreal.AnimSequence))
    ids=[p for p in mapping if ('Idle_Combat_Seq' in p or p.endswith('/Fighter_Idle_Seq'))]
    runs=[p for p in mapping if 'Run' in p and 'Loop' in p and ('F_0_' in p or '_F_0' in p) and 'Combat' in p]
    selected=[('Idle',ids[0]),('Run',runs[0]),('Attack',attack_path)]
    for label,path in selected:
        seq=unreal.load_asset(mapping[path]);src=unreal.load_asset(path)
        poses=[]
        for fraction in [0,.25,.5,.75,1]:
            time=seq.get_play_length()*fraction
            opts=unreal.AnimPoseEvaluationOptions();opts.set_editor_property('incorporate_root_motion_into_pose',True)
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,time,opts)
            d={'time':time}
            for bone in ['root','pelvis','head','hand_l','hand_r','foot_l','foot_r','ik_foot_l','ik_foot_r']:
                t=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD)
                d[bone]={'p':[t.translation.x,t.translation.y,t.translation.z],'q':[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w]}
            poses.append(d)
        seq.set_preview_skeletal_mesh(mesh)
        task=unreal.AssetExportTask();task.set_editor_property('object',seq)
        task.set_editor_property('filename',str(out/(role['name']+'_'+label+'.fbx')))
        task.set_editor_property('automated',True);task.set_editor_property('prompt',False);task.set_editor_property('replace_identical',True)
        task.set_editor_property('exporter',unreal.AnimSequenceExporterFBX())
        options=unreal.FbxExportOption();options.set_editor_property('export_preview_mesh',True)
        task.set_editor_property('options',options)
        assert unreal.Exporter.run_asset_export_task(task)
        samples.append({'label':label,'source':path,'target':seq.get_path_name(),'poses':poses})
    report.append({'name':role['name'],'samples':samples})
(out/'samples.json').write_text(json.dumps(report,indent=2))
print('FANTASY_SAMPLE_EXPORT_COMPLETE')
