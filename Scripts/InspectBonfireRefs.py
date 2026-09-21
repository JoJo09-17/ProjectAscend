"""查 NS_Bonfire / NS_Bonfire1 的相互依赖与项目引用关系。

    python Scripts/RunEditorPython.py Scripts/InspectBonfireRefs.py
"""
import json
from pathlib import Path

import unreal

BASE = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
TARGETS = {
    'NS_Bonfire': BASE + 'NS_Bonfire',
    'NS_Bonfire1': BASE + 'NS_Bonfire1',
    'NS_BonfireSmoke': BASE + 'NS_BonfireSmoke',
    'NS_BonfireSmoke2': BASE + 'NS_BonfireSmoke2',
}

registry = unreal.AssetRegistryHelpers.get_asset_registry()
report = {'assets': {}, 'projects_refs': {}}

for label, path in TARGETS.items():
    entry = {'path': path, 'exists': unreal.EditorAssetLibrary.does_asset_exist(path)}
    if entry['exists']:
        package = path.rsplit('/', 1)[0] + '/' + path.rsplit('/', 1)[-1]
        try:
            deps = registry.get_dependencies(package, unreal.AssetRegistryDependencyOptions(
                include_soft_package_references=True,
                include_hard_package_references=True,
                include_searchable_names=False,
                include_soft_management_references=False,
                include_hard_management_references=False))
            entry['depends_on'] = sorted(str(d) for d in deps)
        except Exception as exc:  # noqa: BLE001
            entry['depends_on_error'] = str(exc)
        try:
            refs = registry.get_referencers(package, unreal.AssetRegistryDependencyOptions(
                include_soft_package_references=True,
                include_hard_package_references=True,
                include_searchable_names=False,
                include_soft_management_references=False,
                include_hard_management_references=False))
            entry['referenced_by'] = sorted(str(r) for r in refs)
        except Exception as exc:  # noqa: BLE001
            entry['referenced_by_error'] = str(exc)
    report['assets'][label] = entry

# 项目里所有引用到 Bonfire 的资产（找游戏到底用哪个）
try:
    all_assets = registry.get_assets_by_path('/Game', recursive=True)
    hits = []
    for data in all_assets:
        name = str(data.asset_name)
        if 'Bonfire' in name:
            hits.append(str(data.package_name))
    report['bonfire_assets'] = sorted(hits)
except Exception as exc:  # noqa: BLE001
    report['bonfire_assets_error'] = str(exc)

Path(unreal.Paths.project_saved_dir(), 'BonfireRefs.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_REFS ' + json.dumps(report, ensure_ascii=False))
