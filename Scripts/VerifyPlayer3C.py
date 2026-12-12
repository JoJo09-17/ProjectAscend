import unreal
from pathlib import Path
profile=unreal.load_asset('/Game/Combat/Player/DA_Player3C')
assert profile
for path in [
    '/Game/Combat/Melee/Locomotion/BS_Saber_WalkRun',
    '/Game/Combat/Melee/Locomotion/BS_Saber_RelaxedWalkRun',
    '/Game/Combat/Ranged/Locomotion/BS_Archer_CombatWalkRun',
    '/Game/Combat/Ranged/Locomotion/BS_Archer_RelaxedWalkRun',
    '/Game/Combat/Fighter/BS_Fighter_WalkRun',
    '/Game/Combat/Fighter/BS_Fighter_RelaxedWalkRun']:
    blend=unreal.load_asset(path)
    assert blend,path
    axis=blend.get_editor_property('axis_to_scale_animation')
    assert axis==unreal.BlendSpaceAxis.BSA_NONE,(path,axis)
    unreal.log('PLAYER3C_STRIDE_VERIFIED '+path)
exec((Path(unreal.Paths.project_dir())/'Scripts/VerifyCombatInput.py').read_text(encoding='utf-8'))
unreal.log('PLAYER3C_ASSETS_VERIFIED')
