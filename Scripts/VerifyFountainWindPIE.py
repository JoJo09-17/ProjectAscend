"""Check an ordinary placed NiagaraActor receives the running wind field in PIE."""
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
    run('import unreal; unreal.EditorLevelLibrary.editor_play_simulate(); print("FOUNTAIN_PIE_START")')
    time.sleep(4)
    run('''
import unreal
worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(worlds) == 1, len(worlds)
world = worlds[0]
fields = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindFieldActor)
assert len(fields) == 1, len(fields)
field = fields[0].get_editor_property('field')
fountains = []
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.NiagaraActor):
    for visual in actor.get_components_by_class(unreal.NiagaraComponent):
        asset = visual.get_asset()
        if asset and asset.get_path_name() == '/Game/ArtAsset/VFX/Niagara/NS_Fountain.NS_Fountain':
            fountains.append((actor, visual))
assert len(fountains) == 1, len(fountains)
actor, visual = fountains[0]
print('FOUNTAIN_ACTOR', actor.get_path_name(), actor.get_actor_location())
print('FOUNTAIN_ACTIVE', visual.is_active())
print('WIND_MOTORS', field.get_last_motor_count())
print('FOUNTAIN_BOUND', field.is_niagara_bound(visual))
assert field.is_niagara_bound(visual)
di = visual.get_data_interface('User.WindField')
print('FOUNTAIN_DI', di.get_class().get_name() if di else None)
assert di and di.get_class().get_name() == 'AscendWindNiagaraDataInterface'
print('FOUNTAIN_TEXTURE', di.get_editor_property('texture').get_path_name() if di.get_editor_property('texture') else None)
assert di.get_editor_property('texture')
''')
finally:
    try:
        if connected:
            run('import unreal; unreal.EditorLevelLibrary.editor_end_play(); print("FOUNTAIN_PIE_END")')
    finally:
        remote.stop()
