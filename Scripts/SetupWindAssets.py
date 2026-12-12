"""Create the wind coordinate MPC once through the running editor's Unreal API."""
import os
from pathlib import Path
import sys
import time

engine_root = Path(__file__).resolve().parents[2] / "UnrealEngine"
sys.path.insert(0, str(engine_root / "Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python"))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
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
    result = remote.run_command('''
import unreal
path = "/Game/Combat/Wind/MPC_WindField"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    mpc = unreal.EditorAssetLibrary.load_asset(path)
else:
    mpc = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "MPC_WindField", "/Game/Combat/Wind",
        unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    params = []
    for name, color in [
        ("WindGridMin", unreal.LinearColor(0, 0, 0, 0)),
        ("WindGridSize", unreal.LinearColor(3200, 3200, 3200, 0)),
        ("WindGridDimensions", unreal.LinearColor(32, 32, 16, 0))]:
        param = unreal.CollectionVectorParameter()
        param.set_editor_property("parameter_name", name)
        param.set_editor_property("default_value", color)
        params.append(param)
    mpc.set_editor_property("vector_parameters", params)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mpc)
print("WIND_MPC_READY", mpc.get_path_name())
profile_path = "/Game/Combat/Wind/DA_WindDirectional_Default"
if unreal.EditorAssetLibrary.does_asset_exist(profile_path):
    profile = unreal.EditorAssetLibrary.load_asset(profile_path)
else:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.AscendWindMotorProfile)
    profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "DA_WindDirectional_Default", "/Game/Combat/Wind",
        unreal.AscendWindMotorProfile, factory)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
print("WIND_PROFILE_READY", profile.get_path_name())
''', raise_on_failure=True)
    for item in result.get("output", []):
        print(item.get("output", "").rstrip())
finally:
    remote.stop()
