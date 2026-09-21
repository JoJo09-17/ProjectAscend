"""把写入世界位置的赋值源改接到一个**已有的** getter 上（纯连线，不建节点）。

    python Scripts/RepointWrite.py

动作读 Saved/BonfireRepoint.txt：list | repoint <getterPinNameContains>
"""
from pathlib import Path

import unreal

MODULE = '/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace'
action = Path(unreal.Paths.project_saved_dir(), 'BonfireRepoint.txt').read_text().strip()
parts = action.split()
verb = parts[0] if parts else 'list'
api = unreal.AscendEnergyEditorLibrary
library = unreal.EditorAssetLibrary

module = unreal.load_asset(MODULE)
if not module:
    raise RuntimeError('module missing: ' + MODULE)

report = {'action': action}
if verb == 'list':
    report['getters'] = list(api.list_parameter_getters(module))
elif verb == 'repoint':
    report['repointed'] = api.repoint_write_position_to_getter(module, parts[1])
    report['saved'] = library.save_loaded_asset(module, only_if_is_dirty=False)

for key in sorted(report):
    value = report[key]
    if isinstance(value, list):
        print('--- {} ({} entries)'.format(key, len(value)))
        for line in value:
            print('    {}'.format(line))
    else:
        print('{}={}'.format(key, value))
unreal.log('BONFIRE_REPOINT DONE')
