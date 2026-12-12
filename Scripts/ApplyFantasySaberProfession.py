import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());r=json.loads((root/'Saved/FantasyRoleConfiguration.json').read_text())[0]
bp=unreal.load_asset('/Game/Blueprints/BP_AscendSaber');lib=unreal.EditorAssetLibrary
assert lib.save_loaded_asset(bp,False)
p=root/'Saved/FantasyRoleOriginals/BP_AscendSaber.uasset'
if not p.exists():shutil.copy2(root/'Content/Blueprints/BP_AscendSaber.uasset',p)
c=unreal.get_default_object(bp.generated_class());m=c.get_component_by_class(unreal.SkeletalMeshComponent)
bp.modify();c.modify();m.modify()
m.set_editor_property('skeletal_mesh_asset',unreal.load_asset(r['mesh']));m.set_editor_property('override_materials',[])
m.set_editor_property('anim_class',unreal.load_asset(r['profile']).get_editor_property('locomotion_anim_class'))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert lib.save_loaded_asset(bp,False)
print('SABER_PROFESSION_BLUEPRINT_UPDATED')
