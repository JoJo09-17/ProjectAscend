"""Host Python: run tests and retain full stdout even when Unreal's log sink is disabled."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[4]
engine = root.parent/'UnrealEngine'
test_filter = sys.argv[1] if len(sys.argv)>1 else 'Ascend.Combat.Enemy.ElementalDragon'
report = root/'Saved/Logs'/('ElementalDragonTest.log' if test_filter == 'Ascend.Combat.Enemy.ElementalDragon' else 'ElementalDragonRegression.log')
command = [str(engine/'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'), str(root/'ProjectAscend.uproject'),
           '-ExecCmds=Automation RunTests '+test_filter+'; Quit', '-testexit=Automation Test Queue Empty',
           '-unattended','-nosplash','-nullrhi','-nopause','-stdout']
result = subprocess.run(command,capture_output=True,text=True,errors='replace',cwd=root)
report.write_text(result.stdout+'\n'+result.stderr,encoding='utf-8')
for line in result.stdout.splitlines():
    if 'Test Completed' in line or 'LogAutomationController: Error:' in line:
        print(line)
print('exit=',result.returncode,'report=',report)
sys.exit(result.returncode)
