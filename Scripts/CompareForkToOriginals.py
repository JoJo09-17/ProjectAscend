"""对比 NS_Bonfire / NS_Bonfire1 / NS_Bonfire1_PanelSpace 的发射器与依赖。

    python Scripts/RunEditorPython.py Scripts/CompareForkToOriginals.py
"""
import json
from pathlib import Path

import unreal

BASE = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
TARGETS = {
    'NS_Bonfire': BASE + 'NS_Bonfire',
    'NS_Bonfire1': BASE + 'NS_Bonfire1',
    'NS_Bonfire1_PanelSpace': '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace',
}
# 这几条依赖是判定"到底来自哪个"的关键指纹
FINGERPRINTS = [
    'SKM_Manny_Simple',
    'SkeletalMeshLocation',
    'SphereLocation',
    'AddVelocity',
    'CompletelyEmpty',
    'NE_ParticleCaptureBasic',
    'WriteParticlesToGridBasic',
    'RT_Bonfire',
]

registry = unreal.AssetRegistryHelpers.get_asset_registry()
report = {'assets': {}}

for label, path in TARGETS.items():
    entry = {'path': path, 'exists': unreal.EditorAssetLibrary.does_asset_exist(path)}
    if entry['exists']:
        system = unreal.load_asset(path)
        if system:
            entry['emitter_count'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
            # 从图 dump 里抽发射器名
            lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)
            emitters = []
            for line in lines:
                stripped = line.strip()
                if stripped.startswith('[') and '] nodes=' in stripped:
                    label_part = stripped.split(']')[0].lstrip('[')
                    name = label_part.split('/')[0]
                    if name not in emitters:
                        emitters.append(name)
            entry['emitters'] = emitters
        try:
            deps = registry.get_dependencies(path, unreal.AssetRegistryDependencyOptions(
                include_soft_package_references=True,
                include_hard_package_references=True,
                include_searchable_names=False,
                include_soft_management_references=False,
                include_hard_management_references=False))
            dep_strs = [str(d) for d in deps]
            entry['fingerprints'] = {
                fp: [d for d in dep_strs if fp.lower() in d.lower()]
                for fp in FINGERPRINTS
            }
        except Exception as exc:  # noqa: BLE001
            entry['deps_error'] = str(exc)
    report['assets'][label] = entry

Path(unreal.Paths.project_saved_dir(), 'BonfireForkCompare.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_FORKCMP ' + json.dumps(report, ensure_ascii=False))
