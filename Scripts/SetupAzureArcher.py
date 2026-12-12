"""Install AzureDemonGirl as the playable Archer using the existing fantasy role retarget pipeline."""
import json,runpy
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir())
reports=root/'Saved/AzureArcher'
reports.mkdir(exist_ok=True)
context={'report_dir':reports,'manifest_path':root/'ThirdPartyAssets/AnimeGoat/azure_archer_manifest.json'}
for stage in ('SetupFantasyRoleRigs','RetargetFantasyRoleAnimations','ConfigureFantasyRoleProfiles','CalibrateFantasyRoleSockets'):
    runpy.run_path(str(root/'Scripts'/(stage+'.py')),init_globals=context)
role=json.loads((reports/'FantasyRoleConfiguration.json').read_text())[0]
mesh=unreal.load_asset(role['mesh'])
profile=unreal.load_asset(role['profile'])
anim=profile.locomotion_anim_class
bp=unreal.load_asset('/Game/Blueprints/BP_AscendArcher')
player=unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_Archer')
cdo=unreal.get_default_object(bp.generated_class())
component=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
assert len(profile.ranged_light_stages)==len(profile.ranged_heavy_stages)==4
for montage in [s.montage for s in list(profile.ranged_heavy_stages)+list(profile.ranged_light_stages)]+[profile.get_editor_property('bow_draw_montage'),profile.get_editor_property('bow_release_montage')]:
    assert montage and montage.get_editor_property('skeleton')==mesh.get_editor_property('skeleton'),montage
bp.modify(); component.modify(); cdo.modify(); player.modify()
player.set_editor_property('combat_profile',profile)
component.set_editor_property('skeletal_mesh_asset',mesh)
component.set_editor_property('override_materials',[])
component.set_editor_property('animation_mode',unreal.AnimationMode.ANIMATION_BLUEPRINT)
component.set_editor_property('anim_class',anim)
assert cdo.apply_character_profile()
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
actual=unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.SkeletalMeshComponent)
assert actual.get_editor_property('skeletal_mesh_asset')==mesh and actual.get_editor_property('anim_class')==anim
assert unreal.EditorAssetLibrary.save_loaded_asset(player,False)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
runpy.run_path(str(root/'Scripts/SetupAzureTailPhysics.py'))
print('AZURE_ARCHER_INSTALLED',len(role['animation_remap']))
