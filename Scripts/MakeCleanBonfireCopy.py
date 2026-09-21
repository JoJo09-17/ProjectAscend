"""建立一份干净的 NS_Bonfire 副本（零修改），并 dump InitializeParticle 的输入引脚。

    python Scripts/RunEditorPython.py Scripts/MakeCleanBonfireCopy.py
"""
import json
from pathlib import Path

import unreal

SOURCE = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
FOLDER = '/Game/FluidNinjaLive/FluidProjectile'
NAME = 'NS_Bonfire_Projectile'
DEST = '{}/{}'.format(FOLDER, NAME)

library = unreal.EditorAssetLibrary
report = {'source': SOURCE, 'dest': DEST}

if not library.does_directory_exist(FOLDER):
    library.make_directory(FOLDER)

if library.does_asset_exist(DEST):
    report['already_exists'] = True
else:
    copy = unreal.AscendEnergyEditorLibrary.fork_system_with_emitter(SOURCE, FOLDER, NAME)
    if not copy:
        raise RuntimeError('copy failed')
    report['created'] = copy.get_path_name()
    report['saved'] = library.save_loaded_asset(copy, only_if_is_dirty=False)

system = unreal.load_asset(DEST)
if system:
    report['emitter_count'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system)
    lines = unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system)

    emitters, modules = [], {}
    for line in lines:
        s = line.strip()
        if s.startswith('[') and '] nodes=' in s:
            label = s.split(']')[0].lstrip('[')
            emitter = label.split('/')[0]
            if emitter not in emitters:
                emitters.append(emitter)
            modules.setdefault(emitter, [])
        elif s.startswith('NiagaraNodeFunctionCall '):
            name = s.split("'")[1]
            if name not in modules.get(emitter, []):
                modules.setdefault(emitter, []).append(name)
    report['emitters'] = emitters
    report['modules'] = modules

    # InitializeParticle 的输入引脚（找 Position Offset / Use Position Offset）
    pin_report = {}
    node = None
    for line in lines:
        s = line.rstrip()
        if s.strip().startswith('[') and '] nodes=' in s:
            continue
        if s.strip().startswith('in '):
            if node and 'InitializeParticle' in node:
                pin_report.setdefault(current_graph, []).append(s.strip()[3:])
            continue
        node = s.strip()
        if 'InitializeParticle' in node:
            current_graph = 'seen'
    report['init_particle_inputs'] = pin_report

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    deps = [str(d) for d in registry.get_dependencies(DEST, unreal.AssetRegistryDependencyOptions(
        include_soft_package_references=True, include_hard_package_references=True,
        include_searchable_names=False, include_soft_management_references=False,
        include_hard_management_references=False))]
    for fp in ('SKM_Manny_Simple', 'SkeletalMeshLocation', 'SphereLocation',
               'CompletelyEmpty', 'WriteParticlesToGridBasic'):
        report['dep_' + fp] = [d for d in deps if fp.lower() in d.lower()]

Path(unreal.Paths.project_saved_dir(), 'BonfireCleanCopy.json').write_text(
    json.dumps(report, indent=2, ensure_ascii=False))
unreal.log('BONFIRE_CLEANCOPY2 ' + json.dumps(report, ensure_ascii=False))
