"""列出 FluidNinja 下所有 RenderTarget2D 资产及其对象路径。"""
import json
from pathlib import Path

import unreal

registry = unreal.AssetRegistryHelpers.get_asset_registry()
found = []
for data in registry.get_assets_by_path('/Game/FluidNinjaLive', recursive=True):
    cls = str(data.asset_class_path.asset_name)
    if 'RenderTarget' in cls:
        found.append({'name': str(data.asset_name),
                      'package': str(data.package_name),
                      'object': str(data.package_name) + '.' + str(data.asset_name),
                      'class': cls})

# 也查项目里其它地方
for data in registry.get_assets_by_path('/Game', recursive=True):
    cls = str(data.asset_class_path.asset_name)
    name = str(data.asset_name)
    if 'RenderTarget' in cls and ('Ninja' in name or 'Fluid' in name or 'RT_' in name):
        entry = {'name': name, 'package': str(data.package_name),
                 'object': str(data.package_name) + '.' + name, 'class': cls}
        if entry not in found:
            found.append(entry)

report = {'count': len(found), 'assets': found}
Path(unreal.Paths.project_saved_dir(), 'BonfireRTs.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_RTS ' + json.dumps(report, ensure_ascii=False))
