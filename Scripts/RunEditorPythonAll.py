"""Execute a Python file through every discovered local Unreal editor node (multi-instance triage)."""
from pathlib import Path
import argparse
import os
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument('script', type=Path)
args = parser.parse_args()

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution  # noqa: E402

remote = remote_execution.RemoteExecution()
remote.start()
try:
    deadline = time.monotonic() + 10
    nodes = []
    while time.monotonic() < deadline:
        nodes = [node for node in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(root))]
        if nodes:
            break
        time.sleep(.1)
    print('editors_found={}'.format(len(nodes)))
    for node in nodes:
        print('===== node {} ====='.format(node['node_id']))
        remote.open_command_connection(node['node_id'])
        result = remote.run_command(str(args.script.resolve()).replace('\\', '/'), raise_on_failure=False)
        for entry in result.get('output', []):
            sys.stdout.write('  ' + entry.get('output', '').rstrip() + '\n')
        if not result.get('success'):
            sys.stdout.write('  FAILED: {}\n'.format(result.get('result')))
finally:
    remote.stop()
