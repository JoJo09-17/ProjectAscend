"""Check that a placed wind preset binds its Niagara DI in PIE without modifying the map."""
import os
from pathlib import Path
import sys
import time

project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
connected = False


def run(source):
    result = remote.run_command(source, raise_on_failure=True)
    for item in result.get('output', []):
        print(item.get('output', '').strip())


try:
    deadline = time.monotonic() + 15
    nodes = []
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(project))]
        if nodes:
            break
        time.sleep(.1)
    assert len(nodes) == 1
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('import unreal; unreal.EditorLevelLibrary.editor_play_simulate(); print("WIND_NIAGARA_PIE_START")')
    time.sleep(3)
    run('''
import unreal
worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(worlds) == 1
world = worlds[0]
fields = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindFieldActor)
motors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindMotorActor)
assert len(fields) == 1, len(fields)
visuals = [v for a in motors for v in a.get_components_by_class(unreal.NiagaraComponent)
           if v.get_asset() and unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(v.get_asset(), 'User.WindField')]
assert visuals, [a.get_class().get_name() for a in motors]
field = fields[0].get_editor_property('field')
print('WIND_NIAGARA_PIE_BINDING', field.is_niagara_bound(visuals[0]), visuals[0].get_asset().get_name())
assert field.is_niagara_bound(visuals[0])
active_di = visuals[0].get_data_interface('User.WindField')
print('WIND_NIAGARA_PIE_ACTIVE_DI', active_di.get_class().get_name() if active_di else None)
assert active_di and active_di.get_class().get_name() == 'AscendWindNiagaraDataInterface'
''')
finally:
    try:
        if connected:
            run('import unreal; unreal.EditorLevelLibrary.editor_end_play(); print("WIND_NIAGARA_PIE_END")')
    finally:
        remote.stop()
