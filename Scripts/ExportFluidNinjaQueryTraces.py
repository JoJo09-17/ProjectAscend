"""Export first-repeat Unreal Insights timing regions without opening a UI."""
import argparse, json, subprocess
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument('root',type=Path); a=p.parse_args()
root=a.root.resolve()
exe=Path(__file__).resolve().parents[2]/'UnrealEngine/Engine/Binaries/Win64/UnrealInsights.exe'
jobs=json.loads((root/'jobs.json').read_text(encoding='utf-8'))
for j in jobs:
    if j['repeat']!=1 or not j['trace']: continue
    folder=root/j['id']
    assert (folder/'complete.txt').exists(), folder
    for label,thread in [('GameThread','GameThread'),('RenderThread','Render*'),('RHIThread','RHI*'),('GPU','GPU*')]:
        output=folder/f'timers-{label}.csv'
        if output.exists(): continue
        # UE's command-line parser requires quotes around the VALUE, not the
        # entire -Key=value token as Python's default list2cmdline would emit.
        command=(f'"{exe}" -OpenTraceFile="{(folder/"capture.utrace").as_posix()}" -AutoQuit -NoUI '
            f'-ExecOnAnalysisCompleteCmd="TimingInsights.ExportTimerStatistics {output.as_posix()} -region=NinjaPerf.Steady -threads={thread}" '
            f'-ABSLOG="{(folder/f"Insights-{label}.log").as_posix()}"')
        proc=subprocess.Popen(command,creationflags=subprocess.CREATE_NO_WINDOW,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try: code=proc.wait(timeout=120)
        except subprocess.TimeoutExpired:
            proc.terminate(); proc.wait(timeout=30); raise
        assert code==0 and output.exists(), f'Export failed {j["id"]}/{label}'
    print('Exported '+j['id'],flush=True)
