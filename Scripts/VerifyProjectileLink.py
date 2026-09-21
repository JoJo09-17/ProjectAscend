"""验证手工步骤是否生效：Position Offset 是否已链到 User.ProjectilePosition。

    python Scripts/RunEditorPython.py Scripts/VerifyProjectileLink.py
"""
import json
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile'
system = unreal.load_asset(SYSTEM)
if not system:
    raise RuntimeError('system missing: ' + SYSTEM)

report = {'system': SYSTEM}

# 1) 图 getter 里是否出现了 User.ProjectilePosition
getters = [str(g) for g in unreal.AscendEnergyEditorLibrary.list_parameter_getters(system)]
report['getter_count'] = len(getters)
report['projectile_getters'] = [g for g in getters if 'ProjectilePosition' in g]

# 2) InitializeParticle 的输入引脚 —— 看 PositionOffset 是否被连上
lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
emitter = None
node = None
hits = []
for line in lines:
    s = line.rstrip()
    if s.strip().startswith('[') and '] nodes=' in s:
        emitter = s.strip().split(']')[0].lstrip('[').split('/')[0]
        node = None
        continue
    body = s.strip()
    if not body:
        continue
    if body.startswith('in '):
        if node and 'InitializeParticle' in node:
            low = body.lower()
            if 'positionoffset' in low or 'usepositionoffset' in low or 'projectile' in low:
                hits.append({'emitter': emitter, 'line': body[3:]})
        continue
    node = body

report['init_particle_position_inputs'] = hits
report['link_found'] = any('Projectile' in h['line'] for h in hits)

Path(unreal.Paths.project_saved_dir(), 'BonfireVerifyLink.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_VERIFYLINK ' + json.dumps(report, ensure_ascii=False))
