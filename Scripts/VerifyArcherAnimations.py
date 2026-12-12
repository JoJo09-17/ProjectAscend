"""Validate the runtime Archer stage arrays and their authored release windows."""
import json
from pathlib import Path
import unreal

profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
lib=unreal.AscendMeleeEditorLibrary
mesh=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
assert profile and profile.get_ranged_stage_count(False)==profile.get_ranged_stage_count(True)==4
out={'status':'complete','light':[],'heavy':[]}
for heavy in [False,True]:
    for index in range(profile.get_ranged_stage_count(heavy)):
        montage=profile.get_ranged_stage(heavy,index).montage
        assert montage.get_editor_property('skeleton')==mesh.get_editor_property('skeleton')
        assert str(lib.get_montage_slot(montage))=='RangedSlot'
        assert lib.get_melee_window_count(montage)==0
        timing=lib.get_ranged_timing(montage)
        releases=list(lib.get_ranged_release_times(montage))
        assert releases and 0<releases[0]<=releases[-1]<timing.y<timing.z<montage.get_play_length()
        out['heavy' if heavy else 'light'].append(montage.get_path_name())
assert profile.ranged_heavy_attack.pierce_enemies
# Player may currently use Saber/Fighter; only the Archer BP must bind this profile.
archer=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/AI/BP_Archer'))
assert archer.get_component_by_class(unreal.AscendMeleeCombatComponent).profile==profile
Path(unreal.Paths.project_saved_dir(),'ArcherAnimationVerification.json').write_text(json.dumps(out,indent=2))
unreal.log('ARCHER_ANIMATION_VERIFICATION_COMPLETE')


