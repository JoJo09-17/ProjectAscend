"""探路脚本：复制一个 Niagara module，并查清发射器/系统的可改状态。

    python Scripts/RunEditorPython.py Scripts/ExploreNiagaraDuplicate.py

只做探测，不改任何资产（复制出来的临时资产最后会删掉）。
"""
import unreal

MODULE = '/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic'
EMITTER = '/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic'
SYSTEM = '/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire'
TEMP_FOLDER = '/Game/FluidNinjaLive/_PanelSpaceProbe'
library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

report = {}


def probe_duplicate(source, name, cls=None):
    dest = '{}/{}'.format(TEMP_FOLDER, name)
    if library.does_asset_exist(dest):
        library.delete_asset(dest)
    try:
        copy = library.duplicate_asset(source, dest)
    except Exception as error:
        return 'duplicate raised {}: {}'.format(type(error).__name__, error)
    return copy


if not library.does_directory_exist(TEMP_FOLDER):
    library.make_directory(TEMP_FOLDER)

module_copy = probe_duplicate(MODULE, 'WriteParticlesToGridBasic_PanelSpace')
report['module_duplicate'] = '{} class={}'.format(
    module_copy.get_path_name() if module_copy else None,
    module_copy.get_class().get_name() if module_copy else None)

emitter_copy = probe_duplicate(EMITTER, 'NE_ParticleCaptureBasic_PanelSpace')
report['emitter_duplicate'] = '{} class={}'.format(
    emitter_copy.get_path_name() if emitter_copy else None,
    emitter_copy.get_class().get_name() if emitter_copy else None)

system_copy = probe_duplicate(SYSTEM, 'NS_Bonfire_PanelSpace')
report['system_duplicate'] = '{} class={}'.format(
    system_copy.get_path_name() if system_copy else None,
    system_copy.get_class().get_name() if system_copy else None)

# 图上能拿到什么？
if module_copy:
    source = None
    for prop in ('latest_source', 'graph_source', 'script_source'):
        try:
            source = module_copy.get_editor_property(prop)
            report['module_source_prop'] = '{} -> {}'.format(prop, type(source).__name__)
            break
        except Exception as error:
            report['module_source_prop_{}'.format(prop)] = 'ERR {}'.format(type(error).__name__)
    if source is not None:
        graph = None
        for prop in ('node_graph', 'niagara_graph'):
            try:
                graph = source.get_editor_property(prop)
                report['module_graph_prop'] = '{} -> {}'.format(prop, type(graph).__name__)
                break
            except Exception as error:
                report['module_graph_prop_{}'.format(prop)] = 'ERR {}'.format(type(error).__name__)
        if graph is not None:
            try:
                nodes = graph.get_editor_property('nodes')
                report['module_node_count'] = len(nodes) if nodes else 0
                report['module_node_classes'] = sorted({n.get_class().get_name() for n in nodes})[:20]
            except Exception as error:
                report['module_nodes'] = 'ERR {}: {}'.format(type(error).__name__, error)

# 发射器/系统的可改状态
for label, asset in (('emitter', emitter_copy), ('system', system_copy)):
    if not asset:
        continue
    for prop in ('is_inheritable', 'template_asset_description'):
        try:
            report['{}_{}'.format(label, prop)] = str(asset.get_editor_property(prop))
        except Exception as error:
            report['{}_{}'.format(label, prop)] = 'ERR {}'.format(type(error).__name__)

# 系统里的发射器句柄（决定能不能换模块）
if system_copy:
    report['system_emitters'] = unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(system_copy)
    report['system_user_params'] = [str(n) for n in
                                    unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(system_copy)]

for key in sorted(report):
    print('{}={}'.format(key, report[key]))
unreal.log('EXPLORE_DONE')
