"""Check automatic local field creation in PIE without changing a map."""
import os
from pathlib import Path
import sys
import time

engine_root = Path(__file__).resolve().parents[2] / "UnrealEngine"
sys.path.insert(0, str(engine_root / "Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python"))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()

def run(code):
    result = remote.run_command(code, raise_on_failure=True)
    for item in result.get("output", []):
        print(item.get("output", "").rstrip())

try:
    project_root = Path(__file__).resolve().parents[1]
    deadline = time.monotonic() + 60
    nodes = []
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get("project_root", ""))) == os.path.normcase(str(project_root))]
        if nodes:
            break
        time.sleep(.25)
    if len(nodes) != 1:
        raise RuntimeError(f"Expected one ProjectAscend editor, found {len(nodes)}")
    remote.open_command_connection(nodes[0]["node_id"])
    run('import unreal; unreal.EditorLevelLibrary.editor_play_simulate(); print("WIND_PIE_REQUESTED")')
    time.sleep(3)
    run('''
import unreal
worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert worlds, "PIE world did not start"
for world in worlds:
    fields = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindFieldActor)
    print("WIND_PIE_FIELDS", world.get_name(), len(fields))
    assert len(fields) == 1, "Expected one auto-created local wind field"
    field = fields[0].get_editor_property("field")
    assert field.get_wind_volume() is not None
    print("WIND_PIE_GRID_MIN", field.get_grid_min())
    assert abs(field.get_grid_min().x) > 1, "Runtime field did not tick"
''')
finally:
    try:
        run('import unreal; unreal.EditorLevelLibrary.editor_end_play(); print("WIND_PIE_ENDED")')
    finally:
        remote.stop()
