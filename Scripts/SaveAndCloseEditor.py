"""Save all dirty packages through the local editor API, then request normal shutdown.

Run with host Python, passing --engine-root if the sibling UnrealEngine differs.
Never kill the editor, and never close it when saving fails.
"""
import argparse
import os
from pathlib import Path
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument('--engine-root', type=Path, default=Path(__file__).resolve().parents[2] / 'UnrealEngine')
parser.add_argument('--probe', action='store_true')
args = parser.parse_args()
sys.path.insert(0, str(args.engine_root / 'Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

project_root = Path(__file__).resolve().parents[1]
remote = remote_execution.RemoteExecution()
remote.start()
try:
    deadline = time.monotonic() + 8
    nodes = []
    while time.monotonic() < deadline:
        nodes = [node for node in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(project_root))]
        if nodes:
            break
        time.sleep(.1)
    if len(nodes) != 1:
        raise RuntimeError(f'Expected exactly one ProjectAscend editor, found {len(nodes)}. Editor was not closed.')
    remote.open_command_connection(nodes[0]['node_id'])
    if args.probe:
        print(remote.run_command('import unreal; print(unreal.Paths.project_dir())', raise_on_failure=True))
    else:
        # Separate verified save from quit so a disconnect during shutdown cannot
        # obscure whether the packages were safely written.
        print(remote.run_command(
            'import unreal\n'
            'assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True), "Save failed; keeping editor open"\n'
            'assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages(), "Unsaved content remains"\n'
            'assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "Unsaved maps remain"\n'
            'print("PROJECT_ASCEND_SAVE_ALL_CONFIRMED")', raise_on_failure=True))
        remote.run_command('unreal.SystemLibrary.quit_editor()', raise_on_failure=True)
finally:
    remote.stop()
