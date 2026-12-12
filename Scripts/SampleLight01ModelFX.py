import unreal, json, time, traceback
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'Light01ModelFX'
out.mkdir(exist_ok=True)
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
m=profile.light_attacks[0].montage
deps=unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(m.get_outer().get_path_name(),unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
seqs=[unreal.load_asset(str(d)) for d in deps if str(d).startswith('/Game/')]
seqs=[s for s in seqs if isinstance(s,unreal.AnimSequence)]
assert len(seqs)==1
seq=seqs[0]
rows=[]
for i in range(61):
    t=i/120
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
    hand=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD)
    weapon=unreal.MathLibrary.compose_transforms(profile.weapon_attachments[0].offset,hand)
    root=unreal.AnimPoseExtensions.get_bone_pose(pose,'root',unreal.AnimPoseSpaces.WORLD)
    rows.append({'t':t,'root':list(root.translation.to_tuple()),'base':list(weapon.translation.to_tuple()),'tip':list(unreal.MathLibrary.transform_location(weapon,unreal.Vector(0,0,100)).to_tuple())})
(out/'trajectory.json').write_text(json.dumps(rows,indent=2))
mesh=unreal.load_asset('/Game/ArtAsset/VFX/Meshes/daoguan')
task=unreal.AssetExportTask()
task.object=mesh
task.filename=str(out/'daoguan.obj')
task.automated=True
task.prompt=False
task.replace_identical=True
task.exporter=unreal.StaticMeshExporterOBJ()
assert unreal.Exporter.run_asset_export_task(task)
print('MESH',mesh.get_bounds())
s=unreal.load_asset('/Game/Combat/FX/NS_AttackMelee_001')
print('OBJECT_API',[n for n in dir(unreal) if 'outer' in n.lower() or 'object_iterator' in n.lower()])
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
component=unreal.NiagaraFunctionLibrary.spawn_system_at_location(world,s,unreal.Vector(),auto_destroy=False,auto_activate=False)
start=time.monotonic()
def capture(dt):
    if time.monotonic()-start<1: return
    unreal.unregister_slate_post_tick_callback(handle)
    report=[]
    try:
        component.set_force_solo(True)
        component.activate(True)
        for i in range(12):
            component.advance_simulation(1,1/60)
            cache=unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(component)
            result=unreal.NiagaraSimCacheFunctionLibrary.capture_niagara_sim_cache_immediate(cache,unreal.NiagaraSimCacheCreateParameters(),component)
            cache=result[1] if isinstance(result,tuple) else result
            row={'t':(i+1)/60}
            if cache and cache.get_num_frames():
                name=cache.get_emitter_name(0)
                for attr,method in [('Position','read_position_attribute'),('Scale','read_vector_attribute'),('MeshOrientation','read_quat_attribute'),('Lifetime','read_float_attribute'),('DynamicMaterialParameter','read_vector4_attribute')]:
                    try: row[attr]=[str(v) for v in getattr(cache,method)(attr,name)]
                    except Exception as e: row[attr]=str(e)
            report.append(row)
    except Exception: report.append({'error':traceback.format_exc()})
    finally:
        component.destroy_component(component)
        (out/'simulation.json').write_text(json.dumps(report,indent=2))
        print('MODEL_FX_SAMPLED')
handle=unreal.register_slate_post_tick_callback(capture)
