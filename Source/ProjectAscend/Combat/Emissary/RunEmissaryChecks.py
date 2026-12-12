from pathlib import Path
import subprocess,sys
root=Path(__file__).resolve().parents[4]
filter=sys.argv[1] if len(sys.argv)>1 else 'Ascend.Combat.Enemy.ElementalEmissary'
command=[str(root.parent/'UnrealEngine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'),str(root/'ProjectAscend.uproject'),'-ExecCmds=Automation RunTests '+filter+'; Quit','-testexit=Automation Test Queue Empty','-unattended','-nosplash','-nullrhi','-nopause','-stdout','-log=EmissaryAutomation.log']
r=subprocess.run(command,capture_output=True,text=True,errors='replace',cwd=root)
report=root/'Saved/Logs/EmissaryRegression.log'
report.write_text(r.stdout+'\n'+r.stderr,encoding='utf-8')
for line in r.stdout.splitlines():
    if 'Test Completed' in line or 'LogAutomationController: Error:' in line:print(line)
print('exit=',r.returncode,'report=',report)
sys.exit(r.returncode)
