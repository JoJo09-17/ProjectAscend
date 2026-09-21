"""Save and quit one specific Unreal editor instance when several share the project.

The duplicate-editor case makes RemoteExecution.open_command_connection pick an
arbitrary node, so target the instance by its OS process id. Saving is verified
before quitting, and the editor is never killed.
"""
from pathlib import Path
import argparse
import os
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument('--pid', type=int, required=True)
parser.add_argument('--engine-root', type=Path, default=Path(__file__).resolve().parents[2] / 'UnrealEngine')
args = parser.parse_args()

project_root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(args.engine_root / 'Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution  # noqa: E402

remote = remote_execution.RemoteExecution()
remote.start()
try:
    deadline = time.monotonic() + 10
    nodes = []
    while time.monotonic() < deadline:
        nodes = [node for node in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(project_root))]
        if len(nodes) > 1:
            break
        time.sleep(.1)
    print('editors_found={}'.format(len(nodes)))

    target = None
    for node in nodes:
        remote.open_command_connection(node['node_id'])
        probe = remote.run_command('import os; print(os.getpid())', raise_on_failure=True)
        pid = int(probe['output'][0]['output'].strip())
        print('  node {} -> pid {}'.format(node['node_id'], pid))
        if pid == args.pid:
            target = node
            break
        remote.close_command_connection()
    if target is None:
        raise RuntimeError('No editor with pid {} was found'.format(args.pid))

    print(remote.run_command(
        'import unreal\n'
        'assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True), "Save failed; keeping editor open"\n'
        'assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages(), "Unsaved content remains"\n'
        'assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "Unsaved maps remain"\n'
        'print("PROJECT_ASCEND_SAVE_ALL_CONFIRMED")', raise_on_failure=True))
    try:
        remote.run_command('unreal.SystemLibrary.quit_editor()', raise_on_failure=False)
    except Exception as error:  # the socket drops while the editor shuts down
        print('quit request sent (connection closed: {})'.format(error))
    print('PROJECT_ASCEND_QUIT_REQUESTED_FOR_PID={}'.format(args.pid))
finally:
    remote.stop()
