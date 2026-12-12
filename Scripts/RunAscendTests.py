"""Run the Ascend automation tests in a separate headless editor process.

    python Scripts/RunAscendTests.py [filter]

A separate process is used rather than in-editor automation: these tests are latent, and the engine's
own automation runner is what advances them reliably. The process exit code is the result, so this is
usable from a build script, and it can run while an editor is open.

The default filter is `Ascend.Energy`; pass `Ascend` to run the whole project suite.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT.parent / 'UnrealEngine'
EDITOR_CMD = ENGINE / 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
FILTER = sys.argv[1] if len(sys.argv) > 1 else 'Ascend.Energy'
REPORT = ROOT / 'Saved/Logs/AscendTests.log'

command = [
    str(EDITOR_CMD),
    str(ROOT / 'ProjectAscend.uproject'),
    '-ExecCmds=Automation RunTests {}; Quit'.format(FILTER),
    '-testexit=Automation Test Queue Empty',
    '-unattended', '-nosplash', '-nullrhi', '-nopause', '-stdout',
    '-ABSLOG={}'.format(REPORT.as_posix()),
]
print('running: {}'.format(' '.join(command)))
# The engine log is not UTF-8 on Windows; keep an undecodable byte from killing the reader thread.
completed = subprocess.run(command, capture_output=True, text=True, errors='ignore', cwd=str(ROOT))

log_text = REPORT.read_text(errors='ignore') if REPORT.exists() else completed.stdout
done = [line for line in log_text.splitlines() if 'Test Completed' in line]
for line in done:
    print(line.split('LogAutomationController: Display: ')[-1])
summary = re.search(r'(\d+)/(\d+) tests passed', log_text)
print('exit={} {}'.format(completed.returncode,
                         summary.group(0) if summary else '{} test(s) reported'.format(len(done))))
if completed.returncode != 0:
    print('\n'.join(log_text.splitlines()[-30:]))
sys.exit(completed.returncode)
