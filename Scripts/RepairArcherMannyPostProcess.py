"""Restore missing Pose Driver asset references in the Archer demo post-process BP."""
import unreal,re,shutil,json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
out=root/'Saved/PostProcessRepair';out.mkdir(exist_ok=True)
folder='/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Rigs'
bp=unreal.load_asset(folder+'/ABP_Manny_PostProcess')
source=root/'Content/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Rigs/ABP_Manny_PostProcess.uasset'
backup=out/'ABP_Manny_PostProcess.before.uasset'
if not backup.exists():shutil.copy2(source,backup)
def export(name):
 t=unreal.AssetExportTask();t.object=bp;t.filename=str(out/name);t.automated=True;t.prompt=False;t.exporter=unreal.ObjectExporterT3D()
 assert unreal.Exporter.run_asset_export_task(t)
 return (out/name).read_text(encoding='utf-8')
text=export('before.t3d')
pairs=re.findall(r'Begin Object Name="(AnimGraphNode_PoseDriver_\d+)"[\s\S]*?Node=\([^\n]*?SourceBones=\(\(BoneName="([^"]+)"',text)
assert len(pairs)==14,pairs
plan=[]
for node_name,bone in pairs:
 node=unreal.find_object(None,bp.get_path_name()+':AnimGraph.'+node_name)
 value=node.get_editor_property('node')
 pose=unreal.load_asset(folder+'/Poses/Manny/Manny_'+bone+'_pose')
 assert pose and pose.get_editor_property('skeleton')==bp.get_editor_property('target_skeleton'),bone
 current=value.get_editor_property('pose_asset')
 assert current is None or current==pose,(bone,current)
 plan.append((node,value,pose,bone))
for node,value,pose,bone in plan:
 value.set_editor_property('pose_asset',pose)
 node.set_editor_property('node',value)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
text=export('after.t3d')
# ErrorMsg text can remain cached after success; bHasCompilerMessage is the live flag.
errors=[line.strip() for line in text.splitlines() if 'bHasCompilerMessage=True' in line]
assert not errors,errors
assert 'Status=BS_Error' not in text
for node,value,pose,bone in plan:assert node.get_editor_property('node').get_editor_property('pose_asset')==pose
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
report={'asset':bp.get_path_name(),'repaired':[{'bone':bone,'pose':pose.get_path_name()} for _,_,pose,bone in plan],'errors':errors,'status_lines':[line.strip() for line in text.splitlines() if line.strip().startswith('Status=')]}
(out/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report))

