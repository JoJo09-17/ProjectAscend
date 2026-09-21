"""Execute a Python file through the project's local Unreal editor connection."""
from pathlib import Path
import argparse, os, sys, time
parser = argparse.ArgumentParser()
parser.add_argument('script', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution
remote = remote_execution.RemoteExecution()
remote.start()
try:
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        nodes = [node for node in remote.remote_nodes if os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(root))]
        if nodes: break
        time.sleep(.1)
    assert len(nodes) == 1, 'Expected exactly one project editor'
    remote.open_command_connection(nodes[0]['node_id'])
    print(remote.run_command(str(args.script.resolve()).replace('\\', '/'), raise_on_failure=True))
finally:
    remote.stop()
