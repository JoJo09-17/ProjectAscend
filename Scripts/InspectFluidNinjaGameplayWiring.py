"""Read-only follow-up: how the fluid system is actually wired into gameplay assets."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'
registry = unreal.AssetRegistryHelpers.get_asset_registry()
report = {}


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return default if default is not None else f'<{type(exc).__name__}: {exc}>'


def deps(package):
    opts = unreal.AssetRegistryDependencyOptions(
        include_soft_package_references=True, include_hard_package_references=True,
        include_searchable_names=False, include_soft_management_references=False,
        include_hard_management_references=False)
    values = safe(lambda: list(registry.get_dependencies(package, opts)), [])
    return [str(v) for v in values]


INTERESTING = ('/Game/FluidNinjaLive', '/Game/ArtAsset/VFX/Fluids', '/Script/FluidNinjaCpp')
TARGETS = [
    '/Game/Blueprints/BP_AscendPlayerCharacter',
    '/Game/Blueprints/BP_AscendFighter',
    '/Game/ArtAsset/VFX/Fluids/Character/DA/DA_Fluid_Character_Fire',
    '/Game/ArtAsset/VFX/Fluids/Character/DA/DA_Fluid_Character_Water',
    '/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_001',
    '/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_002',
    '/Game/__ExternalActors__/Maps/DevelopmentMap/B/LB/53ZUVY876HMJLMU602966M',
]
for pkg in TARGETS:
    report.setdefault('fluid_deps', {})[pkg] = [d for d in deps(pkg) if d.startswith(INTERESTING)]


def subobjects(blueprint_path):
    bp = unreal.load_asset(blueprint_path)
    if bp is None:
        return 'load failed'
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = safe(lambda: list(subsystem.k2_gather_subobject_data_for_blueprint(bp)), [])
    out = []
    for handle in handles:
        data = safe(lambda h=handle: subsystem.k2_find_subobject_data_from_handle(h))
        obj = safe(lambda d=data: unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d))
        cls = safe(lambda o=obj: o.get_class().get_name(), None)
        name = safe(lambda o=obj: o.get_name(), None)
        out.append({'name': name, 'class': cls})
    return out


for path in ['/Game/Blueprints/BP_AscendPlayerCharacter', '/Game/Blueprints/BP_AscendFighter']:
    subs = subobjects(path)
    if isinstance(subs, list):
        report.setdefault('fluid_components', {})[path] = [
            s for s in subs if s['class'] and ('Fluid' in s['class'] or 'Ninja' in s['class'])]
        report.setdefault('all_subobject_count', {})[path] = len(subs)
    else:
        report['fluid_components'][path] = subs

fluids = safe(lambda: list(registry.get_assets_by_path('/Game/ArtAsset/VFX/Fluids', recursive=True)), [])
report['project_fluid_assets'] = sorted(str(a.package_name) for a in fluids)

docs = safe(lambda: [str(p) for p in (ROOT / 'Docs').glob('*.md')], [])
report['docs'] = docs

(OUT / 'gameplay_wiring.json').write_text(json.dumps(report, indent=1, ensure_ascii=False), encoding='utf-8')
print('fluid deps of gameplay assets:')
for pkg, values in report['fluid_deps'].items():
    print(' -', pkg)
    for v in values:
        print('     ', v)
print()
print('fluid components on characters:')
for pkg, values in report.get('fluid_components', {}).items():
    print(' -', pkg, '| subobjects:', report.get('all_subobject_count', {}).get(pkg))
    for v in (values if isinstance(values, list) else [values]):
        print('     ', v)
print()
print('project fluid assets (/Game/ArtAsset/VFX/Fluids):')
for a in report['project_fluid_assets']:
    print('   ', a)
