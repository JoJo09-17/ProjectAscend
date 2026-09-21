"""List every locally discovered Unreal editor node (diagnostic for duplicate editors)."""
import os
import sys
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution  # noqa: E402

remote = remote_execution.RemoteExecution()
remote.start()
try:
    time.sleep(3.0)
    nodes = list(remote.remote_nodes)
    print('node_count={}'.format(len(nodes)))
    for node in nodes:
        matches = os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(root))
        print('  pid={} machine={} project_root={} match={}'.format(
            node.get('node_id'), node.get('machine'), node.get('project_root'), matches))
    live = [n for n in nodes
            if os.path.normcase(os.path.realpath(n.get('project_root', ''))) == os.path.normcase(str(root))]
    for node in live:
        remote.open_command_connection(node['node_id'])
        print('--- probe {} ---'.format(node.get('node_id')))
        print(remote.run_command(
            "import os, unreal\n"
            "print('editor_pid={}'.format(os.getpid()))\n"
            "print('has_dash_prop={}'.format(hasattr(unreal.AscendMeleeAttack, 'hit_half_width')))\n"
            "print('profile_class_ok={}'.format(unreal.AscendMeleeProfile is not None))\n",
            raise_on_failure=True))
finally:
    remote.stop()
