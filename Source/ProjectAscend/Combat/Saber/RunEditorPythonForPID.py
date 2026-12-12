"""Run an editor script only in the explicitly selected local editor process."""
import argparse
import os
from pathlib import Path
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument('pid', type=int)
parser.add_argument('script', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(root.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
try:
    time.sleep(3)
    found = False
    for node in remote.remote_nodes:
        if os.path.normcase(os.path.realpath(node.get('project_root', ''))) != os.path.normcase(str(root)):
            continue
        remote.open_command_connection(node['node_id'])
        probe = remote.run_command('import os; print("EDITOR_PID=" + str(os.getpid()))', raise_on_failure=True)
        lines = [item.get('output', '').strip() for item in probe.get('output', [])]
        if 'EDITOR_PID=' + str(args.pid) not in lines:
            remote.close_command_connection()
            continue
        found = True
        result = remote.run_command(str(args.script.resolve()).replace('\\', '/'), raise_on_failure=True)
        print(result)
        assert result.get('success'), result
        break
    assert found, 'Selected editor process was not found'
finally:
    remote.stop()
