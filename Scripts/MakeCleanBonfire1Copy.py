"""建一份干净的 NS_Bonfire1 副本，不做任何修改。

    python Scripts/RunEditorPython.py Scripts/MakeCleanBonfire1Copy.py

与旧的 BuildPanelSpaceSystem.py 的区别：**不 fork 模块、不 retarget 写入调用** ——
因为那条改动实测是 no-op（见 Docs/BonfireWorldSpaceWrite.md）。
"""
import json
from pathlib import Path

import unreal

SOURCE = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1'
FOLDER = '/Game/FluidNinjaLive/PanelSpace'
NAME = 'NS_Bonfire1_Projectile'
DEST = '{}/{}'.format(FOLDER, NAME)

library = unreal.EditorAssetLibrary
report = {'source': SOURCE, 'dest': DEST}

if not library.does_directory_exist(FOLDER):
    library.make_directory(FOLDER)

if library.does_asset_exist(DEST):
    # DuplicateAsset 遇到已存在的资产会直接返回旧的 —— 这里显式报错，避免拿到陈旧副本
    report['already_exists'] = True
    report['action'] = 'skipped (delete it first if you want a fresh copy)'
else:
    copy = unreal.AscendEnergyEditorLibrary.fork_system_with_emitter(SOURCE, FOLDER, NAME)
    if not copy:
        raise RuntimeError('copy failed')
    report['created'] = copy.get_path_name()
    report['saved'] = library.save_loaded_asset(copy, only_if_is_dirty=False)

    # 指纹校验：必须与 NS_Bonfire1 一致
    lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(copy)
    emitters = []
    for line in lines:
        s = line.strip()
        if s.startswith('[') and '] nodes=' in s:
            n = s.split(']')[0].lstrip('[').split('/')[0]
            if n not in emitters:
                emitters.append(n)
    report['emitter_count'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(copy)
    report['emitters'] = emitters

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    deps = [str(d) for d in registry.get_dependencies(DEST, unreal.AssetRegistryDependencyOptions(
        include_soft_package_references=True, include_hard_package_references=True,
        include_searchable_names=False, include_soft_management_references=False,
        include_hard_management_references=False))]
    for fp in ('SKM_Manny_Simple', 'SkeletalMeshLocation', 'VisualizedParticles',
               'CompletelyEmpty', 'WriteParticlesToGridBasic'):
        report['dep_' + fp] = [d for d in deps if fp.lower() in d.lower()]

Path(unreal.Paths.project_saved_dir(), 'BonfireCleanCopy.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_CLEANCOPY ' + json.dumps(report, ensure_ascii=False))
