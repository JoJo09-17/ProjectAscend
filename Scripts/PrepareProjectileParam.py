"""在副本上准备好 User 参数，并把 InitializeParticle 的 Position Offset 常量清零。

    python Scripts/RunEditorPython.py Scripts/PrepareProjectileParam.py
"""
import json
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile'
PARAM = 'User.ProjectilePosition'

system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report = {'system': SYSTEM, 'param': PARAM}

report['exists_before'] = bool(
    unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, PARAM))

# 建 Vector 用户参数（默认零）
report['ensure'] = bool(unreal.AscendEnergyEditorLibrary.ensure_vector_user_parameter(
    system, PARAM, unreal.Vector(0.0, 0.0, 0.0)))

# 把之前试出来的 rapit-iteration 常量归零，避免留实验残留
for module, name in (('InitializeParticle', 'Position Offset'),
                     ('InitializeParticle', 'Position'),
                     ('InitializeParticle', 'UsePositionOffset')):
    written = unreal.AscendEnergyEditorLibrary.set_module_input_on_system(
        system, module, name, 'X=0.000 Y=0.000 Z=0.000')
    report['zeroed_{}_{}'.format(module, name.replace(' ', ''))] = written

report['saved'] = unreal.EditorAssetLibrary.save_loaded_asset(system, only_if_is_dirty=False)

# 用 getter 列表确认参数确实在系统上
lines = unreal.AscendEnergyEditorLibrary.list_parameter_getters(system)
report['param_in_getters'] = [str(g) for g in lines if PARAM.split('.')[-1] in str(g)][:6]
report['getter_count'] = len(lines)

Path(unreal.Paths.project_saved_dir(), 'BonfirePrepareParam.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_PREPARE ' + json.dumps(report, ensure_ascii=False))
