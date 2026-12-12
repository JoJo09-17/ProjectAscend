import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Character/Monster/T2/EarthElemental'
report={}
mesh=unreal.load_asset(root+'/Meshes/SK_EarthElemental')
print('MESH',mesh.get_bounds(),[(str(m.material_slot_name),str(m.material_interface)) for m in mesh.get_editor_property('materials')])
opts=unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.RAW)
for path in unreal.EditorAssetLibrary.list_assets(root+'/Animations'):
    seq=unreal.load_asset(path)
    if not isinstance(seq,unreal.AnimSequence):continue
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,0,opts)
    bones=unreal.AnimPoseExtensions.get_bone_names(pose)
    if not report:print('BONES',[str(b) for b in bones])
    samples=[]
    for f in [0,.125,.25,.375,.5,.625,.75,.875,1]:
        p=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,seq.get_play_length()*f,opts)
        samples.append({str(b):str(unreal.AnimPoseExtensions.get_bone_pose(p,b,unreal.AnimPoseSpaces.WORLD)) for b in bones[:5]})
    report[seq.get_name()]={'length':seq.get_play_length(),'samples':samples}
    print(seq.get_name(),seq.get_play_length(),samples[0],samples[-1])
for path in unreal.EditorAssetLibrary.list_assets(root+'/Materials/Instances'):
    mat=unreal.load_asset(path)
    print('MATERIAL',mat.get_name(),'SCALARS',list(unreal.MaterialEditingLibrary.get_scalar_parameter_names(mat)),'VECTORS',list(unreal.MaterialEditingLibrary.get_vector_parameter_names(mat)))
Path(unreal.Paths.project_saved_dir(),'EmissarySourceAssets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
