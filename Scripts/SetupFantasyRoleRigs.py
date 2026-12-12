import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
manifest=json.loads(globals().get('manifest_path',root/'ThirdPartyAssets/AnimeGoat/gameplay_manifest.json').read_text())
assets=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
report=[]
source=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
source_rig=unreal.load_asset('/Game/Combat/Melee/Rigs/IKR_Manny')
for ch in manifest:
    folder='/Game/ArtAsset/Character/'+ch['name']+'/Gameplay'
    name='SK_'+ch['name']+'_'+ch['role']
    mesh=unreal.load_asset(folder+'/Mesh/'+name)
    if not mesh:
        ui=unreal.FbxImportUI()
        for k,v in dict(automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH,
          import_as_skeletal=True,import_mesh=True,import_animations=False,import_materials=False,import_textures=False,create_physics_asset=True).items():ui.set_editor_property(k,v)
        task=unreal.AssetImportTask()
        for k,v in dict(filename=ch['fbx'],destination_path=folder+'/Mesh',destination_name=name,automated=True,save=True,options=ui,factory=unreal.FbxFactory()).items():task.set_editor_property(k,v)
        assets.import_asset_tasks([task]);mesh=unreal.load_asset(folder+'/Mesh/'+name)
    assert mesh
    modifier=unreal.SkeletonModifier();assert modifier.set_skeletal_mesh(mesh)
    root_scale=modifier.get_bone_transform('root',False).scale3d
    assert abs(root_scale.x-1)<.001 and abs(root_scale.y-1)<.001 and abs(root_scale.z-1)<.001,root_scale
    slots=mesh.get_editor_property('materials')
    for i,slot in enumerate(slots):
        n=str(slot.get_editor_property('material_slot_name'))
        mat=unreal.load_asset('/Game/ArtAsset/Character/'+ch['name']+'/Materials/MI_'+n[2:])
        assert mat,n
        slot.set_editor_property('material_interface',mat);slots[i]=slot
    mesh.set_editor_property('materials',slots)
    for obj in [mesh,mesh.get_editor_property('skeleton'),mesh.get_editor_property('physics_asset')]:
        assert obj;assert lib.save_loaded_asset(obj,False)
    rig_name='IKR_'+ch['name']
    rig=unreal.load_asset(folder+'/Rigs/'+rig_name) or assets.create_asset(rig_name,folder+'/Rigs',unreal.IKRigDefinition,unreal.IKRigDefinitionFactory())
    c=unreal.IKRigController.get_controller(rig);assert c.set_skeletal_mesh(mesh)
    for chain in c.get_retarget_chains():c.remove_retarget_chain(chain.chain_name)
    assert c.set_retarget_root('pelvis')
    chains=[('Root','root','root'),('Spine','spine_01','spine_03'),('Neck','neck_01','neck_02'),('Head','head','head')]
    for side,s in [('Left','l'),('Right','r')]:
        chains += [(side+'Clavicle','clavicle_'+s,'clavicle_'+s),(side+'Arm','upperarm_'+s,'hand_'+s),
                   (side+'Leg','thigh_'+s,'foot_'+s),(side+'Toe','ball_'+s,'ball_'+s)]
        chains += [(side+f.title(),f+'_01_'+s,f+'_03_'+s) for f in ['thumb','index','middle','ring','pinky']]
    for chain,start,end in chains:c.add_retarget_chain(chain,start,end,'None')
    assert lib.save_loaded_asset(rig,False)
    rtg_name='RTG_Manny_'+ch['name']
    rtg=unreal.load_asset(folder+'/Rigs/'+rtg_name) or assets.create_asset(rtg_name,folder+'/Rigs',unreal.IKRetargeter,unreal.IKRetargetFactory())
    controller=unreal.IKRetargeterController.get_controller(rtg)
    for side,r in [(unreal.RetargetSourceOrTarget.SOURCE,source_rig),(unreal.RetargetSourceOrTarget.TARGET,rig)]:
        controller.set_ik_rig(side,r);controller.assign_ik_rig_to_all_ops(side,r)
        controller.reset_retarget_pose('Default Pose',[],side)
    controller.auto_map_chains(unreal.AutoMapChainType.EXACT,True)
    controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    assert lib.save_loaded_asset(rtg,False)
    report.append({'name':ch['name'],'role':ch['role'],'mesh':mesh.get_path_name(),'retargeter':rtg.get_path_name(),'folder':folder})
(globals().get('report_dir', root/'Saved')/'FantasyRoleRigs.json').write_text(json.dumps(report,indent=2))
print('FANTASY_ROLE_RIGS_COMPLETE')
