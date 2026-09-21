"""列出系统的全部参数 getter + 探测候选用户参数是否存在。

    python Scripts/RunEditorPython.py Scripts/ListUserParams.py

路径读 Saved/BonfireTrace.txt（只读）。
"""
import json
from pathlib import Path

import unreal

action_file = Path(unreal.Paths.project_saved_dir(), 'BonfireTrace.txt')
target = action_file.read_text().strip() if action_file.exists() else \
    '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1'

system = unreal.load_asset(target)
if not system:
    raise RuntimeError('system missing: ' + target)

report = {'target': target}

# 1) 系统上所有参数 getter
try:
    getters = unreal.AscendEnergyEditorLibrary.list_parameter_getters(system)
    report['getter_count'] = len(getters)
    report['getters'] = sorted({str(g) for g in getters})
except Exception as exc:  # noqa: BLE001
    report['getters_error'] = str(exc)

# 2) 候选用户参数是否存在
CANDIDATES = [
    'WorldGridExtents', 'NumCellsX', 'NumCellsY', 'ResolutionMult', 'ParticleScale',
    'GradientScale', 'AutoSpriteSize', 'DepthScale', 'VelocityScale', 'ClampVelocity',
    'TextureRenderTarget', 'NinjaLiveRenderTarget',
    'Mesh', 'SkeletalMesh', 'SkeletalMeshComponent', 'TargetMesh', 'NinjaMesh',
    'CharacterMesh', 'SourceMesh', 'SampledMesh', 'MeshToSample', 'InputMesh',
    'OwnerMesh', 'Bone', 'Socket', 'SpawnCount', 'ParticleCount', 'Offset',
    'BonfireWorldPos', 'BonfireOffset', 'PanelOrigin', 'ProjectileDirection',
    'ProjectilePosition', 'VeloOffset', 'FlowVelocity', 'WorldPositionOverride',
]
present = {}
for name in CANDIDATES:
    try:
        present[name] = bool(
            unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, name))
    except Exception as exc:  # noqa: BLE001
        present[name] = 'ERR:' + str(exc)
report['user_params'] = present
report['user_params_present'] = sorted(k for k, v in present.items() if v is True)

Path(unreal.Paths.project_saved_dir(), 'BonfireParams.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_PARAMS ' + json.dumps(report, ensure_ascii=False))
