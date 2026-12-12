import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());roles=json.loads((root/'Saved/FantasyRoleConfiguration.json').read_text())
old=json.loads((root/'Saved/FantasyRoleAssetVerification.json').read_text())
refine={p for r in old['roles'] for p in r['ik_refinement']}
count=0
for role in roles:
    for src,dst in role['animation_remap'].items():
        target=unreal.load_asset(dst)
        if not isinstance(target,unreal.AnimSequence):continue
        assert unreal.AscendMeleeEditorLibrary.restore_authored_root_motion(target,unreal.load_asset(src)),dst
        if dst in refine:
            assert unreal.AscendMeleeEditorLibrary.refine_fighter_skill_foot_ik(target,240),dst
        assert unreal.EditorAssetLibrary.save_loaded_asset(target,False),dst
        count+=1
print('FANTASY_ROOT_MOTION_RESTORED',count)
