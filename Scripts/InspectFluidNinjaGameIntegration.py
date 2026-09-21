"""Read-only check: which non-FluidNinja assets/maps actually reference the fluid system."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'
registry = unreal.AssetRegistryHelpers.get_asset_registry()


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return default if default is not None else f'<{type(exc).__name__}: {exc}>'


def package_path(asset_data):
    return str(asset_data.package_name)


def dependencies(asset_data):
    opts = unreal.AssetRegistryDependencyOptions(
        include_soft_package_references=True,
        include_hard_package_references=True,
        include_searchable_names=False,
        include_soft_management_references=False,
        include_hard_management_references=False,
    )
    deps = safe(lambda: list(registry.get_dependencies(asset_data.package_name, opts)), [])
    return [str(d) for d in deps]


def is_fluid(path):
    return path.startswith('/Game/FluidNinjaLive') or path.startswith('/Script/FluidNinjaCpp')


report = {'game_maps': {}, 'other_content_using_fluid': []}

maps = safe(lambda: list(registry.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine', 'World'), True)), [])
report['map_count'] = len(maps)
for asset in maps:
    pkg = package_path(asset)
    if pkg.startswith('/Game/FluidNinjaLive'):
        continue
    fluid_deps = [d for d in dependencies(asset) if is_fluid(d)]
    report['game_maps'][pkg] = fluid_deps
print('maps outside FluidNinjaLive:', json.dumps(report['game_maps'], ensure_ascii=False, indent=1))

all_assets = safe(lambda: list(registry.get_assets_by_path('/Game', recursive=True)), [])
report['content_count'] = len(all_assets)
for asset in all_assets:
    pkg = package_path(asset)
    if pkg.startswith('/Game/FluidNinjaLive'):
        continue
    if any(is_fluid(d) for d in dependencies(asset)):
        report['other_content_using_fluid'].append(pkg)
print('non-fluid assets referencing the fluid system:', report['other_content_using_fluid'])

# Reverse direction: what the 11 C++ level-01 blueprints point at.
samples = [a for a in all_assets if str(a.package_name).startswith('/Game/FluidNinjaLive/Cpp/Level01')]
report['cpp_level01_deps'] = {
    package_path(a): sorted(d for d in dependencies(a) if not str(d).startswith('/Game/FluidNinjaLive'))[:40]
    for a in samples
}

(OUT / 'integration.json').write_text(json.dumps(report, indent=1, ensure_ascii=False), encoding='utf-8')
print('wrote integration.json')
